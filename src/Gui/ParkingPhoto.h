#pragma once

#include "Core/Types.h"

#include <QImage>
#include <QPointF>
#include <QSize>
#include <QWidget>

#include <optional>

namespace psd {

struct PhotoPreview {
    QImage image;
    QSize sourceSize;
};

class ParkingPhoto final : public QWidget {
public:
    explicit ParkingPhoto(QWidget* parent = nullptr);
    void setPhoto(const PhotoPreview& photo, const Slot& slot);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QImage image_;
    Quad quad_;
    SlotState state_ = SlotState::Unknown;
    bool quadDetected_ = false;
    std::optional<QPointF> plateAnchor_;
};

}  // namespace psd
