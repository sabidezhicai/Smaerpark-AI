#include "Gui/ParkingGrid.h"

#include "Gui/SlotAppearance.h"

#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QVariant>

#include <algorithm>
#include <string>
#include <unordered_map>
#include <utility>

namespace psd {
namespace {

constexpr int kGroupLabelWidth = 104;
constexpr int kGridMargin = 16;
constexpr int kTileGap = 12;

struct GroupRow {
    int row;
    int count = 0;
};

}  // namespace

ParkingGrid::ParkingGrid(HoverCallback onHover, SelectCallback onSelect, QWidget* parent)
    : QScrollArea(parent), onHover_(std::move(onHover)), onSelect_(std::move(onSelect)) {
    setObjectName(QStringLiteral("parkingGrid"));
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setMinimumHeight(210);
    setAccessibleName(QStringLiteral("Parking groups"));
}

void ParkingGrid::setParkingLot(const ParkingLot& parkingLot) {
    auto* content = new QWidget;
    content->setObjectName(QStringLiteral("gridContent"));
    auto* layout = new QGridLayout(content);
    layout->setContentsMargins(kGridMargin, kGridMargin, kGridMargin, kGridMargin);
    layout->setSpacing(kTileGap);
    layout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);

    tiles_.clear();
    columnCount_ = 0;
    if (parkingLot.slots.empty()) {
        auto* empty = new QLabel(QStringLiteral("No parking spaces yet. Import a photo to start."));
        empty->setProperty("muted", true);
        layout->addWidget(empty, 0, 0);
    }

    std::unordered_map<std::string, GroupRow> groups;
    for (std::size_t index = 0; index < parkingLot.slots.size(); ++index) {
        const auto& slot = parkingLot.slots[index];
        auto [entry, inserted] =
            groups.try_emplace(slot.group, GroupRow{static_cast<int>(groups.size())});
        auto& group = entry->second;
        if (inserted) {
            auto* label = new QLabel(QString::fromStdString(slot.group));
            label->setObjectName(QStringLiteral("groupLabel"));
            label->setFixedWidth(kGroupLabelWidth);
            layout->addWidget(label, group.row, 0, Qt::AlignVCenter);
        }

        const auto number = slotLabel(slot);
        const auto state = slotStateLabel(slot.state);
        auto* tile = new QPushButton(number + QStringLiteral("\n") + state);
        tile->setObjectName(QStringLiteral("parkingTile"));
        tile->setProperty("slotIndex", QVariant::fromValue(static_cast<qulonglong>(index)));
        tile->setProperty("state", static_cast<int>(slot.state));
        tile->setAccessibleName(QStringLiteral("%1 %2 %3").arg(
            QString::fromStdString(slot.group), number, state));
        tile->setCursor(Qt::PointingHandCursor);
        tile->setFocusPolicy(Qt::StrongFocus);
        tile->installEventFilter(this);
        connect(tile, &QPushButton::clicked, this, [this, index] { onSelect_(index); });
        layout->addWidget(tile, group.row, ++group.count);
        tiles_.push_back(tile);
        columnCount_ = std::max(columnCount_, group.count);
    }

    rowCount_ = static_cast<int>(groups.size());
    setWidget(content);
    resizeTiles();
}

QSize ParkingGrid::sizeHint() const {
    return {QScrollArea::sizeHint().width(), preferredHeight_};
}

bool ParkingGrid::eventFilter(QObject* object, QEvent* event) {
    switch (event->type()) {
        case QEvent::Enter:
        case QEvent::FocusIn:
            onHover_(static_cast<std::size_t>(object->property("slotIndex").toULongLong()));
            break;
        case QEvent::Leave:
        case QEvent::FocusOut:
            onHover_(std::nullopt);
            break;
        default:
            break;
    }
    return QScrollArea::eventFilter(object, event);
}

void ParkingGrid::resizeEvent(QResizeEvent* event) {
    QScrollArea::resizeEvent(event);
    resizeTiles();
}

void ParkingGrid::resizeTiles() {
    int height = minimumHeight();
    if (columnCount_ > 0) {
        const int visibleColumns = std::min(5, columnCount_);
        const int width = viewport()->width() - kGroupLabelWidth - 2 * kGridMargin -
                          kTileGap * visibleColumns;
        const int side = std::clamp(width / visibleColumns, 65, 106);
        for (auto* tile : tiles_) tile->setFixedSize(side, side);
        height = std::max(height, 2 * (kGridMargin + std::max(frameWidth(), 1)) +
                                      rowCount_ * side + (rowCount_ - 1) * kTileGap);
    }
    if (preferredHeight_ != height) {
        preferredHeight_ = height;
        updateGeometry();
    }
}

}  // namespace psd
