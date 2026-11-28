#include "Gui/ParkingPhoto.h"

#include "Gui/SlotAppearance.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPolygonF>
#include <QRectF>
#include <QSizePolicy>

#include <algorithm>

namespace psd {
namespace {

void drawNotice(QPainter& painter, const QRectF& imageArea, QPointF anchor,
                const QString& text, const QColor& color) {
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(15);
    painter.setFont(font);
    const QFontMetricsF metrics(font);
    const QRectF area = imageArea.adjusted(6, 6, -6, -6);
    const qreal width = std::min(area.width(), metrics.horizontalAdvance(text) + 20);
    const qreal height = metrics.height() + 12;
    if (width < metrics.horizontalAdvance(text) || area.height() < height) return;

    const QRectF label(std::clamp(anchor.x() - width / 2, area.left(), area.right() - width),
                       std::clamp(anchor.y() - height / 2, area.top(), area.bottom() - height),
                       width, height);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(17, 25, 39, 235));
    painter.drawRoundedRect(label, 6, 6);
    painter.setPen(color);
    painter.drawText(label, Qt::AlignCenter, text);
}

}  // namespace

ParkingPhoto::ParkingPhoto(QWidget* parent) : QWidget(parent) {
    setMinimumSize(350, 300);
    setAccessibleName(QStringLiteral("Photo and detected parking space boundary"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ParkingPhoto::setPhoto(const PhotoPreview& photo, const Slot& slot) {
    image_ = photo.image;
    quad_ = slot.quad;
    state_ = slot.state;
    quadDetected_ = slot.quadDetected;
    plateAnchor_.reset();
    if (slot.car && slot.car->plateMissing) {
        const auto& box = slot.car->box;
        // 车牌无法定位时，提示放在识别使用的车框下部区域。
        plateAnchor_ = QPointF((box.x + 0.51 * box.width) / photo.sourceSize.width(),
                               (box.y + 0.80 * box.height) / photo.sourceSize.height());
    }
    update();
}

void ParkingPhoto::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor("#172334"));
    if (image_.isNull()) return;

    const QRectF area = QRectF(contentsRect()).adjusted(12, 12, -12, -12);
    const QSizeF fitted = QSizeF(image_.size()).scaled(area.size(), Qt::KeepAspectRatio);
    QRectF imageArea(QPointF(), fitted);
    imageArea.moveCenter(area.center());
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(imageArea, image_);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto pixel = [&](qreal x, qreal y) {
        return QPointF(imageArea.left() + x * imageArea.width(),
                       imageArea.top() + y * imageArea.height());
    };

    if (quadDetected_) {
        const auto color = slotStateColor(state_);
        QPolygonF border;
        border << pixel(quad_.tl.x, quad_.tl.y) << pixel(quad_.tr.x, quad_.tr.y)
               << pixel(quad_.br.x, quad_.br.y) << pixel(quad_.bl.x, quad_.bl.y);
        painter.setPen(QPen(color, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPolygon(border);
    } else {
        drawNotice(painter, imageArea, pixel(0.5, 0.08), QStringLiteral("Space boundary not detected"),
                   QColor("#f4c879"));
    }
    if (plateAnchor_) {
        drawNotice(painter, imageArea, pixel(plateAnchor_->x(), plateAnchor_->y()),
                   kPlateReadFailure, QColor("#ff6977"));
    }
}

}  // namespace psd
