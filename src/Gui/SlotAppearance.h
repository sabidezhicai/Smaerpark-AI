#pragma once

#include "Core/Types.h"

#include <QColor>
#include <QString>

namespace psd {

inline QString slotStateLabel(SlotState state) {
    switch (state) {
        case SlotState::Occupied: return QStringLiteral("Occupied");
        case SlotState::Empty: return QStringLiteral("Vacant");
        case SlotState::Unknown: return QStringLiteral("Unassessed");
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
    return slot.id.empty() || slot.id == u8"未知" ? QStringLiteral("Unknown") : QString::fromStdString(slot.id);
}

inline QString carColorLabel(CarColor color) {
    auto name = QString::fromLatin1(toString(color));
    name[0] = name.at(0).toUpper();
    return name;
}

inline const QString kPlateReadFailure = QStringLiteral("Plate unreadable");

}  // namespace psd
