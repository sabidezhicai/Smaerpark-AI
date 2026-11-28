#include "Gui/ParkingWindow.h"

#include "Application/Application.h"
#include "Gui/ParkingGrid.h"
#include "Gui/ParkingWindowStyle.h"
#include "Gui/SlotAppearance.h"

#include <QCoreApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <algorithm>
#include <cstdio>
#include <utility>

namespace psd {
namespace {

QLabel* label(const QString& text, const char* objectName = nullptr) {
    auto* widget = new QLabel(text);
    widget->setTextFormat(Qt::PlainText);
    if (objectName) widget->setObjectName(QString::fromLatin1(objectName));
    return widget;
}

QFrame* card() {
    auto* frame = new QFrame;
    frame->setObjectName(QStringLiteral("card"));
    return frame;
}

QWidget* createMetricCard(const QString& title, QLabel*& value, const char* styleName) {
    auto* frame = card();
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 9, 16, 9);
    layout->setSpacing(1);
    layout->addWidget(label(title, "muted"));
    value = label(QStringLiteral("0"), styleName);
    layout->addWidget(value);
    return frame;
}

QString carColor(const Slot& slot) {
    return slot.car ? carColorLabel(slot.car->color) : QStringLiteral("—");
}

void showPlate(QLabel* field, const Slot& slot) {
    const bool failed = slot.car && slot.car->plateMissing;
    field->setText(failed ? kPlateReadFailure
                         : slot.car ? QString::fromStdString(slot.car->plate) : QStringLiteral("—"));
    field->setStyleSheet(failed ? QStringLiteral("color: #b42536; font-weight: 600;") : QString());
}

PhotoPreview makePreview(const cv::Mat& image) {
    constexpr int kPreviewSide = 1600;
    const QImage view(image.data, image.cols, image.rows, static_cast<qsizetype>(image.step),
                      QImage::Format_BGR888);
    auto preview = std::max(image.cols, image.rows) > kPreviewSide
        ? view.scaled(kPreviewSide, kPreviewSide, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        : view.copy();
    return {std::move(preview), view.size()};
}

}  // namespace

ParkingWindow::ParkingWindow() {
    setWindowTitle(QStringLiteral("Smaerpark AI"));
    setMinimumSize(740, 620);
    resize(1080, 760);
    setStyleSheet(QString::fromLatin1(kParkingWindowStyle));

    auto* root = new QWidget;
    root->setObjectName(QStringLiteral("root"));
    auto* layout = new QVBoxLayout(root);
    layout->setContentsMargins(26, 18, 26, 14);
    layout->setSpacing(12);
    setCentralWidget(root);

    auto* header = new QHBoxLayout;
    header->addWidget(label(QStringLiteral("Smaerpark AI"), "brand"));
    header->addStretch();
    rerunButton_ = new QPushButton(QStringLiteral("重新检测"));
    header->addWidget(rerunButton_);
    layout->addLayout(header);

    pages_ = new QStackedWidget;
    overview_ = createOverview();
    detail_ = createDetail();
    pages_->addWidget(overview_);
    pages_->addWidget(detail_);
    layout->addWidget(pages_, 1);

    auto* footer = new QHBoxLayout;
    status_ = label(QString(), "muted");
    footer->addWidget(status_, 1);
    importButton_ = new QPushButton(QStringLiteral("导入照片"));
    importButton_->setObjectName(QStringLiteral("primary"));
    footer->addWidget(importButton_);
    layout->addLayout(footer);

    connect(importButton_, &QPushButton::clicked, this, &ParkingWindow::importPhoto);
    connect(rerunButton_, &QPushButton::clicked, this, [this] { analyze(true); });
    connect(&analysis_, &QFutureWatcher<AnalysisResult>::finished, this, &ParkingWindow::analysisFinished);
    connect(new QShortcut(QKeySequence(Qt::Key_I), this), &QShortcut::activated,
            this, &ParkingWindow::importPhoto);
    connect(new QShortcut(QKeySequence(Qt::Key_R), this), &QShortcut::activated,
            this, [this] { analyze(true); });
    connect(new QShortcut(QKeySequence(Qt::Key_Escape), this), &QShortcut::activated, this, [this] {
        if (pages_->currentWidget() == detail_) showOverview();
        else close();
    });
    connect(new QShortcut(QKeySequence(Qt::Key_Q), this), &QShortcut::activated, this, &QWidget::close);
    connect(new QShortcut(QKeySequence(Qt::Key_N), this), &QShortcut::activated,
            this, [this] { moveDetail(1); });
    connect(new QShortcut(QKeySequence(Qt::Key_P), this), &QShortcut::activated,
            this, [this] { moveDetail(-1); });
}

QWidget* ParkingWindow::createOverview() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    layout->addWidget(label(QStringLiteral("车位总览"), "heading"));

    grid_ = new ParkingGrid([this](auto index) { showHover(index); },
                            [this](auto index) { showDetail(index); });
    layout->addWidget(grid_);

    auto* metrics = new QHBoxLayout;
    metrics->setSpacing(12);
    metrics->addWidget(createMetricCard(QStringLiteral("有效车位总数"), total_, "total"));
    metrics->addWidget(createMetricCard(QStringLiteral("已占用"), occupied_, "occupied"));
    metrics->addWidget(createMetricCard(QStringLiteral("空置"), empty_, "available"));
    layout->addLayout(metrics);

    unknown_ = label(QString(), "muted");
    unknown_->hide();
    layout->addWidget(unknown_);

    auto* info = card();
    auto* infoLayout = new QVBoxLayout(info);
    infoLayout->setContentsMargins(16, 8, 16, 12);
    infoLayout->setSpacing(6);
    auto* infoHeader = new QHBoxLayout;
    infoHeader->addWidget(label(QStringLiteral("车位信息"), "section"));
    hoverSlot_ = label(QStringLiteral("将鼠标移到车位方格查看车辆信息"), "muted");
    infoHeader->addSpacing(12);
    infoHeader->addWidget(hoverSlot_, 1);
    infoLayout->addLayout(infoHeader);

    auto* fields = new QHBoxLayout;
    fields->addWidget(label(QStringLiteral("车身颜色"), "muted"));
    hoverColor_ = label(QStringLiteral("—"));
    fields->addWidget(hoverColor_, 1);
    fields->addWidget(label(QStringLiteral("车牌"), "muted"));
    hoverPlate_ = label(QStringLiteral("—"));
    fields->addWidget(hoverPlate_, 1);
    infoLayout->addLayout(fields);
    layout->addWidget(info);
    layout->addStretch();
    return page;
}

QWidget* ParkingWindow::createDetail() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto* header = new QHBoxLayout;
    auto* back = new QPushButton(QStringLiteral("‹  返回总览"));
    connect(back, &QPushButton::clicked, this, &ParkingWindow::showOverview);
    header->addWidget(back);
    detailTitle_ = label(QString(), "heading");
    header->addSpacing(6);
    header->addWidget(detailTitle_, 1);
    layout->addLayout(header);

    auto* content = new QHBoxLayout;
    content->setSpacing(12);
    photo_ = new ParkingPhoto;
    content->addWidget(photo_, 1);

    auto* info = card();
    info->setFixedWidth(258);
    auto* infoLayout = new QVBoxLayout(info);
    infoLayout->setContentsMargins(15, 16, 15, 16);
    infoLayout->setSpacing(13);
    infoLayout->addWidget(label(QStringLiteral("检测结果"), "section"));
    photoSource_ = label(QString(), "muted");
    photoSource_->setWordWrap(true);
    infoLayout->addWidget(photoSource_);

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(12);
    const auto addField = [&](const QString& name, QLabel*& value) {
        value = label(QString());
        form->addRow(label(name, "muted"), value);
    };
    addField(QStringLiteral("车位状态"), detailState_);
    addField(QStringLiteral("车位边界"), geometry_);
    addField(QStringLiteral("整图检出车辆"), detections_);
    addField(QStringLiteral("车身颜色"), detailColor_);
    addField(QStringLiteral("车牌"), detailPlate_);
    addField(QStringLiteral("检测置信度"), confidence_);
    infoLayout->addLayout(form);
    infoLayout->addStretch();
    content->addWidget(info);
    layout->addLayout(content, 1);
    return page;
}

void ParkingWindow::start(bool selfTest) {
    selfTest_ = selfTest;
    analyze(false);
}

void ParkingWindow::analyze(bool force, std::filesystem::path source) {
    if (analyzing_) return;
    analyzing_ = true;
    importButton_->setEnabled(false);
    rerunButton_->setEnabled(false);
    grid_->setEnabled(false);
    status_->setText(source.empty() ? QStringLiteral("正在分析车位…")
                                    : QStringLiteral("正在导入并分析照片…"));
    analysis_.setFuture(QtConcurrent::run(&ParkingWindow::runAnalysis, force, std::move(source)));
}

ParkingWindow::AnalysisResult ParkingWindow::runAnalysis(bool force, const std::filesystem::path& source) {
    AnalysisResult result;
    Application application;
    if (!source.empty()) {
        const auto imported = application.importImage(source);
        switch (imported.error) {
            case Application::ImportError::None:
                result.importedFile = imported.file;
                break;
            case Application::ImportError::ImageRootMissing:
                result.error = QStringLiteral("找不到项目的照片目录。");
                return result;
            case Application::ImportError::InvalidImage:
                result.error = QStringLiteral("无法读取照片，请选择有效的 JPG 或 PNG 文件。");
                return result;
            case Application::ImportError::SaveFailed:
                result.error = QStringLiteral("无法保存照片，请检查项目目录是否可写。");
                return result;
        }
    }
    application.refreshAnalysis(force, [&](const cv::Mat& image) {
        result.photos.push_back(makePreview(image));
    });
    result.lot = application.lot();
    result.detectorReady = application.detectorReady();
    return result;
}

void ParkingWindow::analysisFinished() {
    analyzing_ = false;
    importButton_->setEnabled(true);
    rerunButton_->setEnabled(true);
    grid_->setEnabled(true);
    auto updated = analysis_.result();
    if (!updated.error.isEmpty()) {
        status_->setText(updated.error);
        return;
    }

    result_ = std::move(updated);
    showOverview();
    grid_->setParkingLot(result_.lot);
    const auto stats = result_.lot.stats();
    total_->setText(QString::number(stats.total));
    occupied_->setText(QString::number(stats.occupied));
    empty_->setText(QString::number(stats.empty));
    unknown_->setText(QStringLiteral("另有 %1 个车位未判定").arg(stats.unknown));
    unknown_->setVisible(stats.unknown > 0);
    status_->setText(result_.detectorReady ? QString() : QStringLiteral("车辆检测模型未加载"));

    if (!result_.importedFile.empty()) {
        const auto source = result_.importedFile.generic_u8string();
        const auto& records = result_.lot.slots;
        const auto match = std::find_if(records.begin(), records.end(),
                                        [&](const Slot& slot) { return slot.sourceFile == source; });
        if (match != records.end()) {
            showDetail(static_cast<std::size_t>(match - records.begin()));
        }
    }
    if (selfTest_) {
        QTimer::singleShot(0, this, [this] {
            const bool saved = grab().save(QStringLiteral("selftest_frame.png"));
            if (saved) std::puts("[selftest] selftest_frame.png");
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }
}

void ParkingWindow::importPhoto() {
    if (analyzing_) return;
    const auto file = QFileDialog::getOpenFileName(this, QStringLiteral("选择停车照片"), QString(),
                                                  QStringLiteral("照片 (*.jpg *.jpeg *.png)"));
    if (!file.isEmpty()) analyze(false, std::filesystem::path(file.toStdWString()));
}

void ParkingWindow::showOverview() {
    pages_->setCurrentWidget(overview_);
    showHover(std::nullopt);
}

void ParkingWindow::showHover(std::optional<std::size_t> index) {
    if (!index || *index >= result_.lot.slots.size()) {
        hoverSlot_->setText(QStringLiteral("将鼠标移到车位方格查看车辆信息"));
        hoverColor_->setText(QStringLiteral("—"));
        hoverPlate_->setText(QStringLiteral("—"));
        hoverPlate_->setStyleSheet(QString());
        return;
    }
    const auto& slot = result_.lot.slots[*index];
    hoverSlot_->setText(QStringLiteral("%1 · %2 · %3").arg(
        QString::fromStdString(slot.group), slotLabel(slot), slotStateLabel(slot.state)));
    hoverColor_->setText(carColor(slot));
    showPlate(hoverPlate_, slot);
}

void ParkingWindow::showDetail(std::size_t index) {
    detailIndex_ = index;
    const auto& slot = result_.lot.slots[index];
    detailTitle_->setText(QStringLiteral("车位 %1").arg(slotLabel(slot)));
    photoSource_->setText(QStringLiteral("%1\n%2").arg(
        QString::fromStdString(slot.group),
        QFileInfo(QString::fromStdString(slot.sourceFile)).fileName()));
    detailState_->setText(slotStateLabel(slot.state));
    detailState_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;")
                                   .arg(slotStateColor(slot.state).name()));
    geometry_->setText(slot.quadDetected ? QStringLiteral("已识别") : QStringLiteral("未识别"));
    detections_->setText(result_.detectorReady && slot.quadDetected
        ? QString::number(static_cast<qulonglong>(slot.rawDetections.size())) : QStringLiteral("—"));
    detailColor_->setText(carColor(slot));
    showPlate(detailPlate_, slot);
    confidence_->setText(slot.car ? QString::number(slot.car->score * 100, 'f', 1) + '%'
                                 : QStringLiteral("—"));
    photo_->setPhoto(result_.photos[index], slot);
    pages_->setCurrentWidget(detail_);
}

void ParkingWindow::moveDetail(int offset) {
    if (pages_->currentWidget() != detail_ || analyzing_) return;
    const auto size = result_.lot.slots.size();
    const auto next = offset > 0 ? (detailIndex_ + 1) % size : (detailIndex_ + size - 1) % size;
    showDetail(next);
}

}  // namespace psd
