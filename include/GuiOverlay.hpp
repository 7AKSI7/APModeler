#pragma once

#include "AgroField.hpp"
#include "FieldRenderer.hpp"
#include <string>

struct UiState {
    int field_size_index = 0; // 0 = 50x50 м, 1 = 100x100 м
    int crop_index = 0;
    VisMode vis_mode = VisMode::Realistic;
    bool show_stalks = true;
    bool animate_time = false;

    // Точечное редактирование аномалий
    int active_brush_layer = 0; // 0 = Вымерзание, 1 = Очаги сорняков, 2 = Полегание
    int brush_radius = 0;       // 0 = одна клетка 1x1 м
    bool brush_erase_mode = false;

    // Профиль и параметры работы комбайна
    int swath_row_y = 25;
    float header_width_m = 7.0f;   // ширина захвата жатки (м)
    float combine_speed_kmh = 6.0f; // рабочая скорость комбайна (км/ч)

    FieldConfig field_cfg{};
    std::string status_message;
};

struct UiEvents {
    bool rebuild_geometry = false;
    bool update_colors = false;
    bool reset_camera = false;
};

class GuiOverlay {
public:
    UiEvents draw(AgroField& field, UiState& state, int hover_i, int hover_j);

private:
    void drawSettingsWindow(AgroField& field, UiState& state, UiEvents& events);
    void drawMetricsWindow(AgroField& field, UiState& state, int hover_i, int hover_j);
};