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
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <algorithm>
#include <cstdio>
#include <utility>

namespace psd {
namespace {

const auto kHoverHint = QStringLiteral("Hover over a space to see vehicle details");

QString importErrorMessage(Application::ImportError error) {
    switch (error) {
        case Application::ImportError::ImageRootMissing:
            return QStringLiteral("The project photo folder could not be found.");
        case Application::ImportError::InvalidImage:
            return QStringLiteral("Could not read the photo. Choose a valid JPG or PNG file.");
        case Application::ImportError::AmbiguousSlot:
            return QStringLiteral("Multiple photos match this parking space.");
        case Application::ImportError::SaveFailed:
            return QStringLiteral("Could not save the photo. Check write access to the project folder.");
        case Application::ImportError::None:
            return {};
    }
    return {};
}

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
    rerunButton_ = new QPushButton(QStringLiteral("Reanalyze"));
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
    status_->setWordWrap(true);
    footer->addWidget(status_, 1);
    importButton_ = new QPushButton(QStringLiteral("Import photos"));
    importButton_->setObjectName(QStringLiteral("primary"));
    footer->addWidget(importButton_);
    deleteButton_ = new QPushButton(QStringLiteral("Delete photo"));
    deleteButton_->setObjectName(QStringLiteral("deletePhoto"));
    deleteButton_->hide();
    footer->addWidget(deleteButton_);
    layout->addLayout(footer);

    connect(importButton_, &QPushButton::clicked, this, &ParkingWindow::importPhoto);
    connect(deleteButton_, &QPushButton::clicked, this, &ParkingWindow::deletePhoto);
    connect(pages_, &QStackedWidget::currentChanged, this, [this] {
        deleteButton_->setVisible(pages_->currentWidget() == detail_);
    });
    connect(rerunButton_, &QPushButton::clicked, this, [this] { analyze(AnalysisAction::Reanalyze); });
    connect(&analysis_, &QFutureWatcher<AnalysisResult>::finished, this, &ParkingWindow::analysisFinished);
    connect(new QShortcut(QKeySequence(Qt::Key_I), this), &QShortcut::activated,
            this, &ParkingWindow::importPhoto);
    connect(new QShortcut(QKeySequence(Qt::Key_R), this), &QShortcut::activated,
            this, [this] { analyze(AnalysisAction::Reanalyze); });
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
    layout->addWidget(label(QStringLiteral("Parking overview"), "heading"));

    grid_ = new ParkingGrid([this](auto index) { showHover(index); },
                            [this](auto index) { showDetail(index); });
    layout->addWidget(grid_);

    auto* metrics = new QHBoxLayout;
    metrics->setSpacing(12);
    metrics->addWidget(createMetricCard(QStringLiteral("Assessed spaces"), total_, "total"));
    metrics->addWidget(createMetricCard(QStringLiteral("Occupied"), occupied_, "occupied"));
    metrics->addWidget(createMetricCard(QStringLiteral("Vacant"), empty_, "available"));
    layout->addLayout(metrics);

    unknown_ = label(QString(), "muted");
    unknown_->hide();
    layout->addWidget(unknown_);

    auto* info = card();
    auto* infoLayout = new QVBoxLayout(info);
    infoLayout->setContentsMargins(16, 8, 16, 12);
    infoLayout->setSpacing(6);
    auto* infoHeader = new QHBoxLayout;
    infoHeader->addWidget(label(QStringLiteral("Space details"), "section"));
    hoverSlot_ = label(kHoverHint, "muted");
    infoHeader->addSpacing(12);
    infoHeader->addWidget(hoverSlot_, 1);
    infoLayout->addLayout(infoHeader);

    auto* fields = new QHBoxLayout;
    fields->addWidget(label(QStringLiteral("Vehicle color"), "muted"));
    hoverColor_ = label(QStringLiteral("—"));
    fields->addWidget(hoverColor_, 1);
    fields->addWidget(label(QStringLiteral("License plate"), "muted"));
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
    auto* back = new QPushButton(QStringLiteral("‹  Back to overview"));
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
    infoLayout->addWidget(label(QStringLiteral("Detection results"), "section"));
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
    addField(QStringLiteral("Space status"), detailState_);
    addField(QStringLiteral("Space boundary"), geometry_);
    addField(QStringLiteral("Vehicles in photo"), detections_);
    addField(QStringLiteral("Vehicle color"), detailColor_);
    addField(QStringLiteral("License plate"), detailPlate_);
    addField(QStringLiteral("Confidence"), confidence_);
    infoLayout->addLayout(form);
    infoLayout->addStretch();
    content->addWidget(info);
    layout->addLayout(content, 1);
    return page;
}

void ParkingWindow::start(bool selfTest) {
    selfTest_ = selfTest;
    analyze(AnalysisAction::Refresh);
}

void ParkingWindow::analyze(AnalysisAction action, std::vector<std::filesystem::path> sources) {
    if (analyzing_) return;
    analyzing_ = true;
    importButton_->setEnabled(false);
    deleteButton_->setEnabled(false);
    rerunButton_->setEnabled(false);
    grid_->setEnabled(false);

    auto message = QStringLiteral("Analyzing parking spaces…");
    if (action == AnalysisAction::Import) message = QStringLiteral("Importing photos (%1)…").arg(sources.size());
    if (action == AnalysisAction::Delete) message = QStringLiteral("Deleting photo…");
    status_->setText(message);
    analysis_.setFuture(QtConcurrent::run(&ParkingWindow::runAnalysis, action, std::move(sources)));
}

ParkingWindow::AnalysisResult ParkingWindow::runAnalysis(AnalysisAction action,
                                                        const std::vector<std::filesystem::path>& sources) {
    AnalysisResult result;
    Application application;
    if (action == AnalysisAction::Delete && !application.deleteImage(sources.front())) {
        result.error = QStringLiteral("Could not delete the photo. Check if it is in use or read-only.");
        return result;
    }
    if (action == AnalysisAction::Import) {
        const auto imports = application.importImages(sources);
        if (imports.size() == 1) {
            result.importedFile = imports.front().file;
            result.error = importErrorMessage(imports.front().error);
        } else {
            const auto failed = [](const auto& entry) { return entry.error != Application::ImportError::None; };
            const auto count = std::count_if(imports.begin(), imports.end(), failed);
            result.importSummary = QStringLiteral("Imported %1 of %2 photos.")
                                       .arg(imports.size() - count).arg(imports.size());
            if (count > 0) {
                const auto first = std::find_if(imports.begin(), imports.end(), failed);
                const auto& file = sources[static_cast<std::size_t>(first - imports.begin())];
                result.importSummary += QStringLiteral(" First failure (%1). %2")
                                            .arg(QString::fromStdString(file.filename().u8string()),
                                                 importErrorMessage(first->error));
            }
            if (static_cast<std::size_t>(count) == imports.size()) result.error = result.importSummary;
        }
        if (!result.error.isEmpty()) return result;
    }
    application.refreshAnalysis(action == AnalysisAction::Reanalyze, [&](const std::string& sourceFile, const cv::Mat& image) {
        result.previewsBySource.emplace(sourceFile, makePreview(image));
    });
    result.lot = application.lot();
    result.detectorReady = application.detectorReady();
    result.skippedPhotoCount = application.skippedPhotoCount();
    return result;
}

void ParkingWindow::analysisFinished() {
    analyzing_ = false;
    importButton_->setEnabled(true);
    deleteButton_->setEnabled(true);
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
    unknown_->setText(QStringLiteral("Unassessed spaces (%1)").arg(stats.unknown));
    unknown_->setVisible(stats.unknown > 0);
    QStringList warnings;
    if (!result_.importSummary.isEmpty()) warnings << result_.importSummary;
    if (!result_.detectorReady) warnings << QStringLiteral("Vehicle detection model unavailable");
    if (result_.skippedPhotoCount > 0) {
        warnings << QStringLiteral("Unreadable photos skipped (%1)")
                        .arg(static_cast<qulonglong>(result_.skippedPhotoCount));
    }
    status_->setText(warnings.join(QStringLiteral(" · ")));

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
    const auto files = QFileDialog::getOpenFileNames(this, QStringLiteral("Select parking photos"), QString(),
                                                    QStringLiteral("Images (*.jpg *.jpeg *.png)"));
    if (files.isEmpty()) return;

    std::vector<std::filesystem::path> sources;
    sources.reserve(static_cast<std::size_t>(files.size()));
    for (const auto& file : files) sources.emplace_back(file.toStdWString());
    analyze(AnalysisAction::Import, std::move(sources));
}

void ParkingWindow::deletePhoto() {
    if (analyzing_ || pages_->currentWidget() != detail_) return;
    const auto& slot = result_.lot.slots[detailIndex_];
    const auto file = std::filesystem::u8path(slot.sourceFile);
    const auto name = QFileInfo(QString::fromStdString(slot.sourceFile)).fileName();

    QMessageBox confirm(QMessageBox::Question, QStringLiteral("Delete photo"),
                        QStringLiteral("Permanently delete %1 from the photo library?").arg(name),
                        QMessageBox::Yes | QMessageBox::Cancel, this);
    confirm.setObjectName(QStringLiteral("deletePhotoConfirmation"));
    confirm.setTextFormat(Qt::PlainText);
    confirm.setDefaultButton(QMessageBox::Cancel);
    if (confirm.exec() == QMessageBox::Yes) analyze(AnalysisAction::Delete, {file});
}

void ParkingWindow::showOverview() {
    pages_->setCurrentWidget(overview_);
    showHover(std::nullopt);
}

void ParkingWindow::showHover(std::optional<std::size_t> index) {
    if (!index || *index >= result_.lot.slots.size()) {
        hoverSlot_->setText(kHoverHint);
        hoverColor_->setText(QStringLiteral("—"));
        hoverPlate_->setText(QStringLiteral("—"));
        hoverPlate_->setStyleSheet(QString());
        return;
    }
    const auto& slot = result_.lot.slots[*index];
    hoverSlot_->setText(QStringLiteral("%1 · %2").arg(slotLabel(slot), slotStateLabel(slot.state)));
    hoverColor_->setText(carColor(slot));
    showPlate(hoverPlate_, slot);
}

void ParkingWindow::showDetail(std::size_t index) {
    detailIndex_ = index;
    const auto& slot = result_.lot.slots[index];
    detailTitle_->setText(QStringLiteral("Space %1").arg(slotLabel(slot)));
    photoSource_->setText(QStringLiteral("%1\n%2").arg(
        QString::fromStdString(slot.group),
        QFileInfo(QString::fromStdString(slot.sourceFile)).fileName()));
    detailState_->setText(slotStateLabel(slot.state));
    detailState_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;")
                                   .arg(slotStateColor(slot.state).name()));
    geometry_->setText(slot.quadDetected ? QStringLiteral("Detected") : QStringLiteral("Not detected"));
    detections_->setText(result_.detectorReady && slot.quadDetected
        ? QString::number(static_cast<qulonglong>(slot.rawDetections.size())) : QStringLiteral("—"));
    detailColor_->setText(carColor(slot));
    showPlate(detailPlate_, slot);
    confidence_->setText(slot.car ? QString::number(slot.car->score * 100, 'f', 1) + '%'
                                 : QStringLiteral("—"));
    photo_->setPhoto(result_.previewsBySource.at(slot.sourceFile), slot);
    pages_->setCurrentWidget(detail_);
}

void ParkingWindow::moveDetail(int offset) {
    if (pages_->currentWidget() != detail_ || analyzing_) return;
    const auto size = result_.lot.slots.size();
    const auto next = offset > 0 ? (detailIndex_ + 1) % size : (detailIndex_ + size - 1) % size;
    showDetail(next);
}

}  // namespace psd
