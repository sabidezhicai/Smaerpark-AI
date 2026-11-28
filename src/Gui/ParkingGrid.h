#pragma once

#include <QScrollArea>

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

class QPushButton;
class QResizeEvent;

namespace psd {

struct ParkingLot;

class ParkingGrid final : public QScrollArea {
public:
    using HoverCallback = std::function<void(std::optional<std::size_t>)>;
    using SelectCallback = std::function<void(std::size_t)>;

    ParkingGrid(HoverCallback onHover, SelectCallback onSelect, QWidget* parent = nullptr);
    void setParkingLot(const ParkingLot& parkingLot);
    QSize sizeHint() const override;

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void resizeTiles();

    HoverCallback onHover_;
    SelectCallback onSelect_;
    std::vector<QPushButton*> tiles_;
    int columnCount_ = 0;
    int rowCount_ = 0;
    int preferredHeight_ = 210;
};

}  // namespace psd
