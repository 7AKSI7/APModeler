#include "AgroField.hpp"
#include "FieldRenderer.hpp"
#include "GuiOverlay.hpp"
#include "imgui.h"
#include "raylib.h"
#include "raymath.h"
#include "rlImGui.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace {

struct OrbitCamera {
    Vector3 target{25.0f, 0.0f, 25.0f};
    float distance = 58.0f;
    float yaw_deg = 45.0f;
    float pitch_deg = 38.0f;

    void resetToField(float field_w, float field_h) {
        target = {field_w * 0.5f, 0.0f, field_h * 0.5f};
        distance = std::max(field_w, field_h) * 1.15f;
    }

    void update(Camera3D& cam, float field_w, float field_h, bool ui_captures_mouse) {
        if (!ui_captures_mouse) {
            float wheel = GetMouseWheelMove();
            if (std::abs(wheel) > 0.001f) {
                distance = std::clamp(distance - wheel * 5.0f, 8.0f, 220.0f);
            }

            if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
                Vector2 delta = GetMouseDelta();
                yaw_deg -= delta.x * 0.35f;
                pitch_deg = std::clamp(pitch_deg + delta.y * 0.35f, 8.0f, 88.0f);
            }
        }

        float move_speed = 40.0f * GetFrameTime();
        float yaw_rad = yaw_deg * DEG2RAD;
        Vector3 forward{-std::sin(yaw_rad), 0.0f, -std::cos(yaw_rad)};
        Vector3 right{std::cos(yaw_rad), 0.0f, -std::sin(yaw_rad)};

        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    target = Vector3Add(target, Vector3Scale(forward, move_speed));
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  target = Vector3Subtract(target, Vector3Scale(forward, move_speed));
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) target = Vector3Add(target, Vector3Scale(right, move_speed));
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  target = Vector3Subtract(target, Vector3Scale(right, move_speed));

        target.x = std::clamp(target.x, 0.0f, field_w);
        target.z = std::clamp(target.z, 0.0f, field_h);

        float pitch_rad = pitch_deg * DEG2RAD;
        cam.target = target;
        cam.position.x = target.x + distance * std::cos(pitch_rad) * std::sin(yaw_rad);
        cam.position.y = target.y + distance * std::sin(pitch_rad);
        cam.position.z = target.z + distance * std::cos(pitch_rad) * std::cos(yaw_rad);
    }
};

void loadCyrillicFont() {
#ifdef _WIN32
    const char* font_path = "C:\\Windows\\Fonts\\segoeui.ttf";
    if (std::filesystem::exists(font_path)) {
        ImGuiIO& io = ImGui::GetIO();
        ImFont* font = io.Fonts->AddFontFromFileTTF(
            font_path, 18.0f, nullptr, io.Fonts->GetGlyphRangesCyrillic());
        if (font != nullptr) {
            io.FontDefault = font;
        }
    }
#endif
}

} // namespace

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(1520, 880, "AgroSim 3D — Моделирование агрофона для зерноуборочных комбайнов");
    SetTargetFPS(60);

    rlImGuiSetup(true);
    loadCyrillicFont();

    // По умолчанию стартуем с поля 50 x 50 м (переключается в UI на 100 x 100 м)
    AgroField field(50, 50, 1.0f);
    field.setCrop(CropType::WinterWheat);
    field.time_of_day = 7.5f;

    UiState ui_state;
    ui_state.field_size_index = 0;
    ui_state.swath_row_y = 25;
    field.generate(ui_state.field_cfg);

    FieldRenderer renderer;
    renderer.rebuildGeometry(field);
    renderer.updateColors(field, ui_state.vis_mode);

    GuiOverlay gui;

    Camera3D camera{};
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    OrbitCamera orbit;
    orbit.resetToField(field.getWidth() * field.getCellSize(),
                       field.getHeight() * field.getCellSize());

    int hover_i = -1;
    int hover_j = -1;

    while (!WindowShouldClose()) {
        ImGuiIO& io = ImGui::GetIO();

        if (ui_state.animate_time) {
            field.time_of_day += GetFrameTime() * 1.5f;
            if (field.time_of_day >= 24.0f) field.time_of_day -= 24.0f;
            renderer.updateColors(field, ui_state.vis_mode);
        }

        float field_w = field.getWidth() * field.getCellSize();
        float field_h = field.getHeight() * field.getCellSize();
        orbit.update(camera, field_w, field_h, io.WantCaptureMouse);

        if (!io.WantCaptureMouse) {
            Ray ray = GetScreenToWorldRay(GetMousePosition(), camera);
            if (!renderer.pickCell(field, ray, hover_i, hover_j)) {
                hover_i = -1;
                hover_j = -1;
            }

            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && field.inBounds(hover_i, hover_j)) {
                AnomalyLayer* target_layer = &field.frost_strips;
                if (ui_state.active_brush_layer == 1) target_layer = &field.weed_patches;
                if (ui_state.active_brush_layer == 2) target_layer = &field.lodging_zones;

                target_layer->enabled = true;
                float val = ui_state.brush_erase_mode ? 0.0f : 1.0f;
                field.setAnomalyBrush(*target_layer, hover_i, hover_j, ui_state.brush_radius, val);
                renderer.updateColors(field, ui_state.vis_mode);
            }
        }

        BeginDrawing();
        ClearBackground({32, 38, 46, 255});

        BeginMode3D(camera);
        renderer.draw(field, ui_state.show_stalks, ui_state.swath_row_y,
                      hover_i, hover_j, ui_state.brush_radius);
        EndMode3D();

        rlImGuiBegin();
        UiEvents events = gui.draw(field, ui_state, hover_i, hover_j);
        rlImGuiEnd();

        if (events.rebuild_geometry) {
            renderer.rebuildGeometry(field);
        }
        if (events.update_colors) {
            renderer.updateColors(field, ui_state.vis_mode);
        }
        if (events.reset_camera) {
            orbit.resetToField(field.getWidth() * field.getCellSize(),
                               field.getHeight() * field.getCellSize());
        }

        DrawFPS(GetScreenWidth() - 95, 12);
        EndDrawing();
    }

    rlImGuiShutdown();
    CloseWindow();
    return 0;
}