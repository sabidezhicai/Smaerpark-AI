#include "Gui/ImagePicker.h"

#include <windows.h>
#include <commdlg.h>

#include <array>

namespace psd {

std::filesystem::path chooseParkingImage() {
    std::array<wchar_t, 32768> file{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetActiveWindow();
    dialog.lpstrTitle = L"Select a parking photo";
    dialog.lpstrFilter = L"JPG and PNG images\0*.jpg;*.jpeg;*.png\0";
    dialog.lpstrFile = file.data();
    dialog.nMaxFile = static_cast<DWORD>(file.size());
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                   OFN_HIDEREADONLY | OFN_EXPLORER;
    if (!GetOpenFileNameW(&dialog)) return {};
    return std::filesystem::path(file.data());
}

}  // namespace psd
