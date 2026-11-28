#pragma once

#include "Core/Types.h"

#include <QColor>
#include <QString>

namespace psd {

inline QString slotStateLabel(SlotState state) {
    switch (state) {
        case SlotState::Occupied: return QStringLiteral("已占用");
        case SlotState::Empty: return QStringLiteral("空置");
        case SlotState::Unknown: return QStringLiteral("未判定");
    }
    return {};
}

inline QColor slotStateColor(SlotState state) {
    switch (state) {
        case SlotState::Occupied: return QColor("#d94450");
        case SlotState::Empty: return QColor("#17956c");
        case SlotState::Unknown: return QColor("#68768a");
    }
    return QColor("#68768a");
}

inline QString slotLabel(const Slot& slot) {
    return slot.id.empty() ? QStringLiteral("未知") : QString::fromStdString(slot.id);
}

inline QString carColorLabel(CarColor color) {
    switch (color) {
        case CarColor::White: return QStringLiteral("白色");
        case CarColor::Black: return QStringLiteral("黑色");
        case CarColor::Gray: return QStringLiteral("灰色");
        case CarColor::Silver: return QStringLiteral("银色");
        case CarColor::Red: return QStringLiteral("红色");
        case CarColor::Blue: return QStringLiteral("蓝色");
        case CarColor::Green: return QStringLiteral("绿色");
        case CarColor::Yellow: return QStringLiteral("黄色");
        case CarColor::Brown: return QStringLiteral("棕色");
        case CarColor::Other: return QStringLiteral("其他");
        case CarColor::Unknown: return QStringLiteral("未知");
    }
    return {};
}

inline const QString kPlateReadFailure = QStringLiteral("获取信息失败");

}  // namespace psd
