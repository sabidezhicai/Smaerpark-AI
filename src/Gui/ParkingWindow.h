#pragma once

#include "Core/Types.h"
#include "Gui/ParkingPhoto.h"

#include <QFutureWatcher>
#include <QMainWindow>
#include <QString>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class QLabel;
class QPushButton;
class QStackedWidget;

namespace psd {

class ParkingGrid;

class ParkingWindow final : public QMainWindow {
public:
    ParkingWindow();
    void start(bool selfTest);

private:
    enum class AnalysisAction { Refresh, Reanalyze, Import, Delete };

    struct AnalysisResult {
        ParkingLot lot;
        std::unordered_map<std::string, PhotoPreview> previewsBySource;
        std::filesystem::path importedFile;
        QString importSummary;
        QString error;
        bool detectorReady = false;
        std::size_t skippedPhotoCount = 0;
    };

    QWidget* createOverview();
    QWidget* createDetail();
    void analyze(AnalysisAction action, std::vector<std::filesystem::path> sources = {});
    static AnalysisResult runAnalysis(AnalysisAction action, const std::vector<std::filesystem::path>& sources);
    void analysisFinished();
    void importPhoto();
    void deletePhoto();
    void showOverview();
    void showHover(std::optional<std::size_t> index);
    void showDetail(std::size_t index);
    void moveDetail(int offset);

    QFutureWatcher<AnalysisResult> analysis_;
    AnalysisResult result_;
    std::size_t detailIndex_ = 0;
    bool analyzing_ = false;
    bool selfTest_ = false;

    QStackedWidget* pages_ = nullptr;
    QWidget* overview_ = nullptr;
    QWidget* detail_ = nullptr;
    QPushButton* importButton_ = nullptr;
    QPushButton* deleteButton_ = nullptr;
    QPushButton* rerunButton_ = nullptr;
    QLabel* status_ = nullptr;
    ParkingGrid* grid_ = nullptr;
    QLabel* total_ = nullptr;
    QLabel* occupied_ = nullptr;
    QLabel* empty_ = nullptr;
    QLabel* unknown_ = nullptr;
    QLabel* hoverSlot_ = nullptr;
    QLabel* hoverColor_ = nullptr;
    QLabel* hoverPlate_ = nullptr;
    ParkingPhoto* photo_ = nullptr;
    QLabel* detailTitle_ = nullptr;
    QLabel* photoSource_ = nullptr;
    QLabel* detailState_ = nullptr;
    QLabel* geometry_ = nullptr;
    QLabel* detections_ = nullptr;
    QLabel* detailColor_ = nullptr;
    QLabel* detailPlate_ = nullptr;
    QLabel* confidence_ = nullptr;
};

}  // namespace psd
