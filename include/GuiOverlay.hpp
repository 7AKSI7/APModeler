#pragma once

#include "AgroField.hpp"
#include "FieldRenderer.hpp"
#include <string>

struct UiState {
    int crop_index = 0;
    VisMode vis_mode = VisMode::Realistic;
    bool show_stalks = true;
    bool animate_time = false;

    // Точечное редактирование аномалий
    int active_brush_layer = 0; // 0 = Вымерзание, 1 = Сорняки, 2 = Полегание
    int brush_radius = 0;       // 0 = одна клетка 1x1 м
    bool brush_erase_mode = false;

    // Профиль прохода комбайна
    int swath_row_y = 50;

    FieldConfig field_cfg{};
    std::string status_message;
};

struct UiEvents {
    bool rebuild_geometry = false;
    bool update_colors = false;
};

class GuiOverlay {
public:
    UiEvents draw(AgroField& field, UiState& state, int hover_i, int hover_j);
};