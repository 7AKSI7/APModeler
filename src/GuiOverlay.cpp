#include "GuiOverlay.hpp"
#include "CsvExporter.hpp"
#include "imgui.h"
#include <cstdio>
#include <vector>

UiEvents GuiOverlay::draw(AgroField& field, UiState& state, int hover_i, int hover_j) {
    UiEvents events{};

    ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(390, 740), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Моделирование агрофона (AgroSim 3D)")) {
        // 1. Культура и время суток
        if (ImGui::CollapsingHeader("1. Культура и время суток", ImGuiTreeNodeFlags_DefaultOpen)) {
            const char* crops[] = {"Озимая пшеница", "Яровой ячмень", "Овёс"};
            if (ImGui::Combo("Культура", &state.crop_index, crops, 3)) {
                field.setCrop(static_cast<CropType>(state.crop_index));
                events.update_colors = true;
            }

            int hours = static_cast<int>(field.time_of_day);
            int mins = static_cast<int>((field.time_of_day - static_cast<float>(hours)) * 60.0f);
            char time_label[64];
            std::snprintf(time_label, sizeof(time_label), "Время суток: %02d:%02d", hours, mins);

            if (ImGui::SliderFloat("##time", &field.time_of_day, 0.0f, 23.99f, time_label)) {
                events.update_colors = true;
            }
            ImGui::Checkbox("Анимация суточного цикла", &state.animate_time);
        }

        // 2. Визуализация 3D
        if (ImGui::CollapsingHeader("2. Режим отображения 3D", ImGuiTreeNodeFlags_DefaultOpen)) {
            const char* modes[] = {
                "Реалистичный вид",
                "Урожайность зерна (кг/м²)",
                "Влажность соломы (%)",
                "Влажность зерна (%)",
                "Маски аномалий"
            };
            int mode_idx = static_cast<int>(state.vis_mode);
            if (ImGui::Combo("Карта поля", &mode_idx, modes, 5)) {
                state.vis_mode = static_cast<VisMode>(mode_idx);
                events.update_colors = true;
            }
            ImGui::Checkbox("Показывать 3D-стеблестой", &state.show_stalks);
        }

        // 3. Слои аномалий (глобальные переключатели + полосы)
        if (ImGui::CollapsingHeader("3. Слои аномалий и полосы", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Checkbox("Полосы вымерзания", &field.frost_strips.enabled)) {
                events.update_colors = true;
            }
            if (ImGui::Checkbox("Очаги сорняков", &field.weed_patches.enabled)) {
                events.update_colors = true;
            }
            if (ImGui::Checkbox("Полегание стеблей", &field.lodging_zones.enabled)) {
                events.update_colors = true;
            }

            ImGui::Separator();
            ImGui::Text("Параметры полос вымерзания:");
            bool strip_changed = false;
            strip_changed |= ImGui::SliderFloat("Норма (м)", &state.field_cfg.normal_strip_m, 10.0f, 100.0f, "%.0f м");
            strip_changed |= ImGui::SliderFloat("Вымерзание (м)", &state.field_cfg.frost_strip_m, 5.0f, 100.0f, "%.0f м");
            strip_changed |= ImGui::SliderFloat("Угол полос", &state.field_cfg.strip_angle_deg, -90.0f, 90.0f, "%.0f град.");
            if (strip_changed) {
                field.applyFrostStrips(state.field_cfg.normal_strip_m,
                                       state.field_cfg.frost_strip_m,
                                       state.field_cfg.strip_angle_deg,
                                       state.field_cfg.strip_transition_m);
                events.update_colors = true;
            }
        }

        // 4. Точечное редактирование аномалий мышью
        if (ImGui::CollapsingHeader("4. Точечное редактирование (ЛКМ по полю)", ImGuiTreeNodeFlags_DefaultOpen)) {
            const char* layers[] = {"Вымерзание", "Сорняки", "Полегание"};
            ImGui::Combo("Слой кисти", &state.active_brush_layer, layers, 3);
            ImGui::SliderInt("Радиус кисти (м)", &state.brush_radius, 0, 10);
            ImGui::Checkbox("Режим стирания (убрать аномалию)", &state.brush_erase_mode);
            ImGui::TextDisabled("ЛКМ — применить к ячейке 1x1 м | ПКМ — вращать камеру");
        }

        // 5. Пресеты и генерация рельефа
        if (ImGui::CollapsingHeader("5. Рельеф и пресеты сценариев")) {
            bool relief_changed = false;
            relief_changed |= ImGui::SliderFloat("Амплитуда рельефа", &state.field_cfg.relief_amplitude, 0.0f, 6.0f, "%.1f м");
            relief_changed |= ImGui::SliderFloat("Высота холма", &state.field_cfg.hill_height, -4.0f, 8.0f, "%.1f м");

            if (ImGui::Button("Перегенерировать (новый seed)") || relief_changed) {
                if (!relief_changed) state.field_cfg.seed += 17;
                field.generate(state.field_cfg);
                events.rebuild_geometry = true;
                events.update_colors = true;
            }

            if (ImGui::Button("Пресет: Полосы 50/50")) {
                state.field_cfg.normal_strip_m = 50.0f;
                state.field_cfg.frost_strip_m = 50.0f;
                state.field_cfg.strip_angle_deg = 0.0f;
                field.frost_strips.enabled = true;
                field.applyFrostStrips(50.0f, 50.0f, 0.0f, 1.5f);
                events.update_colors = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Пресет: Без полос")) {
                field.frost_strips.enabled = false;
                events.update_colors = true;
            }
        }

        // 6. Инспектор ячейки 1x1 м под курсором
        if (ImGui::CollapsingHeader("6. Инспектор квадрата (1x1 м)", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (field.inBounds(hover_i, hover_j)) {
                const CellStatic& st = field.getStaticCell(hover_i, hover_j);
                CellDynamic dyn = field.evaluateCell(hover_i, hover_j);

                ImGui::Text("Координаты: X = %d м, Y = %d м", hover_i, hover_j);
                ImGui::Text("Высота z: %.2f м | Уклон: %.1f град.", st.elevation, st.slope_deg);
                ImGui::Separator();
                ImGui::Text("Зерно: %.3f кг/м² (%.1f ц/га)", dyn.grain_mass, dyn.grain_mass * 100.0f);
                ImGui::Text("Солома: %.3f кг/м² | Сорняки: %.3f кг/м²", dyn.straw_mass, dyn.weed_mass);
                ImGui::Text("Общая биомасса: %.3f кг/м² | Высота: %.2f м", dyn.total_mass, dyn.stem_height);
                ImGui::Text("Влажность зерна: %.1f %% | Соломы: %.1f %%", dyn.grain_moisture, dyn.straw_moisture);
            } else {
                ImGui::TextDisabled("Наведите курсор на поле...");
            }
        }

        // 7. Профиль прохода комбайна и экспорт CSV
        if (ImGui::CollapsingHeader("7. Профиль комбайна и экспорт CSV")) {
            ImGui::SliderInt("Линия прохода Y (м)", &state.swath_row_y, 0, field.getHeight() - 1);

            const int w = field.getWidth();
            std::vector<float> grain_prof(static_cast<size_t>(w));
            std::vector<float> moist_prof(static_cast<size_t>(w));
            for (int i = 0; i < w; ++i) {
                CellDynamic d = field.evaluateCell(i, state.swath_row_y);
                grain_prof[static_cast<size_t>(i)] = d.grain_mass;
                moist_prof[static_cast<size_t>(i)] = d.straw_moisture;
            }

            ImGui::PlotLines("Зерно (кг/м²)", grain_prof.data(), w, 0, nullptr, 0.0f, 0.65f, ImVec2(0, 55));
            ImGui::PlotLines("Влажн. соломы (%)", moist_prof.data(), w, 0, nullptr, 12.0f, 34.0f, ImVec2(0, 55));

            if (ImGui::Button("Сохранить всё поле (CSV)")) {
                if (CsvExporter::exportFullGrid(field, "output/field_export.csv")) {
                    state.status_message = "Сохранено: output/field_export.csv";
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Сохранить проход (CSV)")) {
                if (CsvExporter::exportSwathProfile(field, state.swath_row_y, "output/swath_export.csv")) {
                    state.status_message = "Сохранено: output/swath_export.csv";
                }
            }
            if (!state.status_message.empty()) {
                ImGui::TextColored(ImVec4(0.4f, 0.95f, 0.4f, 1.0f), "%s", state.status_message.c_str());
            }
        }
    }
    ImGui::End();

    return events;
}