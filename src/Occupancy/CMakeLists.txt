# Occupancy：占用判定（邻车过滤 + 占用/空置）。
# 依赖：core（读 Slot 的四边形与检测框，回填 state / car）。
add_library(occupancy STATIC OccupancyJudge.cpp)
target_link_libraries(occupancy PUBLIC core)
