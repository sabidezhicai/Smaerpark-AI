#include "Gui/ParkingGrid.h"

#include "Gui/SlotAppearance.h"

#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QVariant>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

namespace psd {
namespace {

constexpr int kGridMargin = 16;
constexpr int kTileGap = 12;
constexpr char kUnnumberedRow = 'Z' + 1;

struct TilePosition {
    std::size_t index;
    char letter = kUnnumberedRow;
    unsigned number = 0;
};

TilePosition tilePosition(std::string_view id, std::size_t index) {
    if (id.size() < 2) return {index};
    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(id.front())));
    if (letter < 'A' || letter > 'Z') return {index};

    unsigned number = 0;
    const auto end = id.data() + id.size();
    const auto parsed = std::from_chars(id.data() + 1, end, number);
    if (parsed.ec != std::errc{} || parsed.ptr != end) return {index};
    return {index, letter, number};
}

}  // namespace

ParkingGrid::ParkingGrid(HoverCallback onHover, SelectCallback onSelect, QWidget* parent)
    : QScrollArea(parent), onHover_(std::move(onHover)), onSelect_(std::move(onSelect)) {
    setObjectName(QStringLiteral("parkingGrid"));
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setMinimumHeight(210);
    setAccessibleName(QStringLiteral("Parking spaces"));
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

    std::vector<TilePosition> positions;
    positions.reserve(parkingLot.slots.size());
    for (std::size_t index = 0; index < parkingLot.slots.size(); ++index) {
        positions.push_back(tilePosition(parkingLot.slots[index].id, index));
    }
    std::stable_sort(positions.begin(), positions.end(), [](const auto& left, const auto& right) {
        return std::tie(left.letter, left.number) < std::tie(right.letter, right.number);
    });

    char currentLetter = '\0';
    int row = -1;
    int column = 0;
    for (const auto& position : positions) {
        if (position.letter != currentLetter) {
            currentLetter = position.letter;
            ++row;
            column = 0;
        }

        const auto index = position.index;
        const auto& slot = parkingLot.slots[index];
        const auto number = slotLabel(slot);
        const auto state = slotStateLabel(slot.state);
        auto* tile = new QPushButton(number + QStringLiteral("\n") + state);
        tile->setObjectName(QStringLiteral("parkingTile"));
        tile->setProperty("slotIndex", QVariant::fromValue(static_cast<qulonglong>(index)));
        tile->setProperty("state", static_cast<int>(slot.state));
        tile->setAccessibleName(QStringLiteral("%1 %2").arg(number, state));
        tile->setCursor(Qt::PointingHandCursor);
        tile->setFocusPolicy(Qt::StrongFocus);
        tile->installEventFilter(this);
        connect(tile, &QPushButton::clicked, this, [this, index] { onSelect_(index); });
        layout->addWidget(tile, row, column++);
        tiles_.push_back(tile);
        columnCount_ = std::max(columnCount_, column);
    }

    rowCount_ = row + 1;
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
        const int width = viewport()->width() - 2 * kGridMargin - kTileGap * (columnCount_ - 1);
        const int side = std::clamp(width / columnCount_, 96, 106);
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
