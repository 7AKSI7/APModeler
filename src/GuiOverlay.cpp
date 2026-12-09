#include "GuiOverlay.hpp"
#include "CsvExporter.hpp"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <vector>

UiEvents GuiOverlay::draw(AgroField& field, UiState& state, int hover_i, int hover_j) {
    UiEvents events{};
    drawSettingsWindow(field, state, events);
    drawMetricsWindow(field, state, hover_i, hover_j);
    return events;
}

void GuiOverlay::drawSettingsWindow(AgroField& field, UiState& state, UiEvents& events) {
    ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(375, 760), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Настройки агрофона")) {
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

            if (ImGui::Button("Утро (06:30)")) { field.time_of_day = 6.5f; events.update_colors = true; }
            ImGui::SameLine();
            if (ImGui::Button("День (15:00)")) { field.time_of_day = 15.0f; events.update_colors = true; }
            ImGui::SameLine();
            if (ImGui::Button("Вечер (20:30)")) { field.time_of_day = 20.5f; events.update_colors = true; }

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
            ImGui::Checkbox("Показывать 3D-растительность", &state.show_stalks);
        }

        // 3. Слои аномалий и засорённости
        if (ImGui::CollapsingHeader("3. Аномалии и засорённость", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Checkbox("Полосы вымерзания", &field.frost_strips.enabled)) {
                events.update_colors = true;
            }
            if (ImGui::Checkbox("Перемешанные сорняки (фон по полю)", &field.diffuse_weeds_enabled)) {
                events.update_colors = true;
            }
            if (field.diffuse_weeds_enabled) {
                if (ImGui::SliderFloat("Плотность фона", &field.diffuse_weed_scale, 0.0f, 2.5f, "x%.2f")) {
                    events.update_colors = true;
                }
            }
            if (ImGui::Checkbox("Локальные очаги сорняков", &field.weed_patches.enabled)) {
                events.update_colors = true;
            }
            if (ImGui::Checkbox("Полегание стеблей", &field.lodging_zones.enabled)) {
                events.update_colors = true;
            }

            ImGui::Separator();
            ImGui::Text("Геометрия полос вымерзания:");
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
        if (ImGui::CollapsingHeader("4. Точечное редактирование (ЛКМ)", ImGuiTreeNodeFlags_DefaultOpen)) {
            const char* layers[] = {"Вымерзание", "Очаги сорняков", "Полегание"};
            ImGui::Combo("Слой кисти", &state.active_brush_layer, layers, 3);
            ImGui::SliderInt("Радиус кисти (м)", &state.brush_radius, 0, 8);
            ImGui::Checkbox("Режим стирания (убрать аномалию)", &state.brush_erase_mode);
            ImGui::TextDisabled("ЛКМ — править клетку 1x1 м | ПКМ — вращать камеру");
        }

        // 5. Размер поля, рельеф и пресеты
        if (ImGui::CollapsingHeader("5. Размер поля, рельеф и пресеты", ImGuiTreeNodeFlags_DefaultOpen)) {
            const char* sizes[] = {"50 x 50 м (2 500 ячеек)", "100 x 100 м (10 000 ячеек)"};
            if (ImGui::Combo("Размер участка", &state.field_size_index, sizes, 2)) {
                int new_dim = (state.field_size_index == 0) ? 50 : 100;
                field.resize(new_dim, new_dim);
                state.swath_row_y = std::min(state.swath_row_y, new_dim - 1);
                field.generate(state.field_cfg);
                events.rebuild_geometry = true;
                events.update_colors = true;
                events.reset_camera = true;
            }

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
    }
    ImGui::End();
}

void GuiOverlay::drawMetricsWindow(AgroField& field, UiState& state, int hover_i, int hover_j) {
    ImGuiIO& io = ImGui::GetIO();
    float win_w = 415.0f;
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - win_w - 12.0f, 42.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(win_w, 730.0f), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Метрики и графики комбайна")) {
        // 1. Инспектор квадрата 1x1 м под курсором
        if (ImGui::CollapsingHeader("1. Инспектор квадрата (1x1 м)", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (field.inBounds(hover_i, hover_j)) {
                const CellStatic& st = field.getStaticCell(hover_i, hover_j);
                CellDynamic dyn = field.evaluateCell(hover_i, hover_j);
                float weed_pct = (dyn.total_mass > 1e-4f) ? (100.0f * dyn.weed_mass / dyn.total_mass) : 0.0f;

                ImGui::Text("Координаты: X = %d м, Y = %d м | z = %.2f м (уклон %.1f°)",
                            hover_i, hover_j, st.elevation, st.slope_deg);
                ImGui::Separator();
                ImGui::Text("Зерно: %.3f кг/м² (%.1f ц/га)", dyn.grain_mass, dyn.grain_mass * 100.0f);
                ImGui::Text("Солома: %.3f кг/м² | Сорняки: %.3f кг/м² (%.1f%%)",
                            dyn.straw_mass, dyn.weed_mass, weed_pct);
                ImGui::Text("Общая биомасса: %.3f кг/м² | Высота: %.2f м", dyn.total_mass, dyn.stem_height);
                ImGui::Text("Влажность зерна: %.1f %% | Влажность соломы: %.1f %%",
                            dyn.grain_moisture, dyn.straw_moisture);
            } else {
                ImGui::TextDisabled("Наведите курсор на квадрат поля...");
            }
        }

        // 2. Расчёт прохода комбайна и графики
        if (ImGui::CollapsingHeader("2. Профиль и подача на проходе комбайна", ImGuiTreeNodeFlags_DefaultOpen)) {
            state.swath_row_y = std::clamp(state.swath_row_y, 0, field.getHeight() - 1);
            ImGui::SliderInt("Линия прохода Y (м)", &state.swath_row_y, 0, field.getHeight() - 1);
            ImGui::SliderFloat("Ширина жатки (м)", &state.header_width_m, 4.0f, 12.0f, "%.1f м");
            ImGui::SliderFloat("Скорость комбайна", &state.combine_speed_kmh, 2.0f, 12.0f, "%.1f км/ч");

            const int w = field.getWidth();
            const float speed_ms = state.combine_speed_kmh / 3.6f;

            std::vector<float> grain_prof(static_cast<size_t>(w));
            std::vector<float> feed_prof(static_cast<size_t>(w));
            std::vector<float> moist_prof(static_cast<size_t>(w));
            std::vector<float> elev_prof(static_cast<size_t>(w));

            double sum_grain = 0.0;
            double sum_moist = 0.0;
            double sum_weed_pct = 0.0;
            double sum_feed = 0.0;
            float min_feed = 1e9f;
            float max_feed = 0.0f;

            for (int i = 0; i < w; ++i) {
                const CellStatic& st = field.getStaticCell(i, state.swath_row_y);
                CellDynamic d = field.evaluateCell(i, state.swath_row_y);

                // Секундная подача массы q = m_total * B_жатки * V_комбайна (кг/с)
                float q_feed = d.total_mass * state.header_width_m * speed_ms;

                grain_prof[static_cast<size_t>(i)] = d.grain_mass;
                feed_prof[static_cast<size_t>(i)] = q_feed;
                moist_prof[static_cast<size_t>(i)] = d.straw_moisture;
                elev_prof[static_cast<size_t>(i)] = st.elevation;

                sum_grain += d.grain_mass;
                sum_moist += d.straw_moisture;
                sum_weed_pct += (d.total_mass > 1e-4f) ? (100.0 * d.weed_mass / d.total_mass) : 0.0;
                sum_feed += q_feed;
                min_feed = std::min(min_feed, q_feed);
                max_feed = std::max(max_feed, q_feed);
            }

            ImGui::Separator();
            ImGui::Text("Средняя урожайность: %.1f ц/га | Засорённость: %.1f %%",
                        (sum_grain / w) * 100.0, sum_weed_pct / w);
            ImGui::Text("Средняя влажность соломы: %.1f %%", sum_moist / w);
            ImGui::Text("Подача в молотилку q: ср. %.2f кг/с (мин %.2f / макс %.2f)",
                        sum_feed / w, min_feed, max_feed);

            ImGui::Separator();
            ImGui::PlotLines("Зерно (кг/м²)", grain_prof.data(), w, 0, nullptr, 0.0f, 0.65f, ImVec2(0, 62));
            ImGui::PlotLines("Подача q (кг/с)", feed_prof.data(), w, 0, nullptr, 0.0f, max_feed * 1.15f + 0.1f, ImVec2(0, 62));
            ImGui::PlotLines("Влажн. соломы (%)", moist_prof.data(), w, 0, nullptr, 12.0f, 35.0f, ImVec2(0, 62));
            ImGui::PlotLines("Рельеф z (м)", elev_prof.data(), w, 0, nullptr, -5.0f, 8.0f, ImVec2(0, 55));
        }

        // 3. Экспорт CSV в output/
        if (ImGui::CollapsingHeader("3. Экспорт данных (CSV)", ImGuiTreeNodeFlags_DefaultOpen)) {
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
}