#pragma once

#include "AgroTypes.hpp"

class AgroField {
public:
    AgroField(int width = 100, int height = 100, float cell_size = 1.0f);

    void setCrop(CropType type);
    void generate(const FieldConfig& cfg);

    // Перегенерация только полос вымерзания (удобно крутить в реальном времени)
    void applyFrostStrips(float normal_width_m, float frost_width_m,
                          float angle_deg, float transition_m = 1.5f);

    // Точечное редактирование аномалий (для клика мышью по клетке 1x1 м или кисти)
    void toggleAnomalyCell(AnomalyLayer& layer, int i, int j);
    void setAnomalyCell(AnomalyLayer& layer, int i, int j, float value);
    void setAnomalyBrush(AnomalyLayer& layer, int center_i, int center_j,
                         int radius_cells, float value);

    // Мгновенный расчёт всех характеристик ячейки (i, j) в текущий час time_of_day
    CellDynamic evaluateCell(int i, int j) const;

    int getWidth() const { return width_; }
    int getHeight() const { return height_; }
    float getCellSize() const { return cell_size_; }
    bool inBounds(int i, int j) const;

    const CellStatic& getStaticCell(int i, int j) const;
    const CropParams& getCrop() const { return current_crop_; }

    float time_of_day = 8.0f; // часы [0.0 .. 24.0)

    // Публичные слои аномалий для прямого связывания с чекбоксами UI
    AnomalyLayer frost_strips;
    AnomalyLayer weed_patches;
    AnomalyLayer lodging_zones;

private:
    int width_;
    int height_;
    float cell_size_;
    float mean_elevation_ = 0.0f;

    CropParams current_crop_;
    std::vector<CellStatic> grid_;

    void computeSlopes();
};