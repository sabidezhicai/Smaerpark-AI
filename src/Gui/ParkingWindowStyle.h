#pragma once

namespace psd {

inline constexpr char kParkingWindowStyle[] = R"(
    QMainWindow, QWidget#root { background: #eff3f8; }
    QLabel { color: #202e43; font-size: 14px; }
    QLabel#brand { color: #172941; font-size: 27px; font-weight: 700; }
    QLabel#heading { font-size: 21px; font-weight: 700; }
    QLabel#section { font-size: 16px; font-weight: 700; }
    QLabel#muted, QLabel[muted="true"] { color: #54647a; }

    QMessageBox#deletePhotoConfirmation { background-color: #ffffff; }
    QMessageBox#deletePhotoConfirmation QLabel { color: #202e43; }

    QFrame#card, QScrollArea#parkingGrid {
        background: white;
        border: 1px solid #d6e0eb;
        border-radius: 9px;
    }
    QWidget#gridContent { background: white; }
    QLabel#total, QLabel#occupied, QLabel#available {
        color: #233957; font-size: 27px; font-weight: 700;
    }
    QLabel#occupied { color: #b12b3b; }
    QLabel#available { color: #107658; }

    QPushButton {
        background: white;
        color: #273d59;
        border: 1px solid #c4d2e1;
        border-radius: 7px;
        padding: 7px 14px;
        font-size: 14px;
        font-weight: 600;
    }
    QPushButton:hover { background: #e6eef8; border-color: #95acc7; }
    QPushButton:pressed { background: #d8e5f5; }
    QPushButton:focus { border-color: #3776bc; }
    QPushButton:disabled { color: #6f7d90; background: #e3e9f2; }
    QPushButton#primary { background: #255a9b; color: white; border-color: #255a9b; }
    QPushButton#primary:hover { background: #1d487f; }
    QPushButton#primary:focus { border: 2px solid #85b4ee; }
    QPushButton#primary:disabled { background: #798fa9; border-color: #798fa9; }
    QPushButton#deletePhoto:enabled { color: #b42536; border-color: #e0a6ae; }
    QPushButton#deletePhoto:enabled:hover { background: #fae9eb; }

    QPushButton#parkingTile {
        padding: 2px;
        background: #e8edf4;
        color: #40506a;
        border: 1px solid #b9c7d8;
        border-radius: 9px;
        font-size: 15px;
        font-weight: 700;
    }
    QPushButton#parkingTile[state="1"] {
        background: #fae9eb;
        color: #8d2736;
        border-color: #e0a6ae;
    }
    QPushButton#parkingTile[state="2"] {
        background: #e2f4ec;
        color: #176246;
        border-color: #9ad0b9;
    }
    QPushButton#parkingTile:hover, QPushButton#parkingTile:focus {
        border: 2px solid #3977bd;
    }
)";

}  // namespace psd
