#include "FieldRenderer.hpp"
#include "AgroMath.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>

namespace {

Color lerpColor(Color a, Color b, float t) {
    t = AgroMath::clampf(t, 0.0f, 1.0f);
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        255
    };
}

// Тепловая карта от красного через жёлтый к зелёному
Color heatRedYellowGreen(float t) {
    t = AgroMath::clampf(t, 0.0f, 1.0f);
    if (t < 0.5f) {
        return lerpColor({210, 55, 45, 255}, {235, 200, 50, 255}, t * 2.0f);
    }
    return lerpColor({235, 200, 50, 255}, {45, 175, 75, 255}, (t - 0.5f) * 2.0f);
}

// Тепловая карта влажности (сухо-жёлтый -> бирюзовый -> глубокий синий)
Color heatMoisture(float t) {
    t = AgroMath::clampf(t, 0.0f, 1.0f);
    if (t < 0.5f) {
        return lerpColor({225, 195, 95, 255}, {65, 185, 205, 255}, t * 2.0f);
    }
    return lerpColor({65, 185, 205, 255}, {30, 75, 195, 255}, (t - 0.5f) * 2.0f);
}

} // namespace

FieldRenderer::FieldRenderer() = default;

FieldRenderer::~FieldRenderer() {
    unloadMeshIfNeeded();
}

void FieldRenderer::unloadMeshIfNeeded() {
    if (mesh_uploaded_) {
        UnloadMesh(terrain_mesh_);
        terrain_mesh_ = Mesh{};
        mesh_uploaded_ = false;
    }
}

void FieldRenderer::rebuildGeometry(const AgroField& field) {
    unloadMeshIfNeeded();

    const int w = field.getWidth();
    const int h = field.getHeight();
    const float cs = field.getCellSize();

    cached_w_ = w;
    cached_h_ = h;

    const int vx_count = w + 1;
    const int vz_count = h + 1;
    const int total_verts = vx_count * vz_count;
    const int total_tris = w * h * 2;

    terrain_mesh_.vertexCount = total_verts;
    terrain_mesh_.triangleCount = total_tris;

    terrain_mesh_.vertices = static_cast<float*>(MemAlloc(total_verts * 3 * sizeof(float)));
    terrain_mesh_.normals = static_cast<float*>(MemAlloc(total_verts * 3 * sizeof(float)));
    terrain_mesh_.colors = static_cast<unsigned char*>(MemAlloc(total_verts * 4 * sizeof(unsigned char)));
    terrain_mesh_.indices = static_cast<unsigned short*>(MemAlloc(total_tris * 3 * sizeof(unsigned short)));

    // 1. Вершины сетки (высота в узле = среднее соседних ячеек)
    for (int j = 0; j <= h; ++j) {
        for (int i = 0; i <= w; ++i) {
            float sum_z = 0.0f;
            int cnt = 0;
            for (int dj = -1; dj <= 0; ++dj) {
                for (int di = -1; di <= 0; ++di) {
                    int ci = i + di;
                    int cj = j + dj;
                    if (field.inBounds(ci, cj)) {
                        sum_z += field.getStaticCell(ci, cj).elevation;
                        ++cnt;
                    }
                }
            }
            float elev = (cnt > 0) ? (sum_z / static_cast<float>(cnt)) : 0.0f;
            int v_idx = j * vx_count + i;

            terrain_mesh_.vertices[v_idx * 3 + 0] = static_cast<float>(i) * cs;
            terrain_mesh_.vertices[v_idx * 3 + 1] = elev;
            terrain_mesh_.vertices[v_idx * 3 + 2] = static_cast<float>(j) * cs;

            terrain_mesh_.normals[v_idx * 3 + 0] = 0.0f;
            terrain_mesh_.normals[v_idx * 3 + 1] = 1.0f;
            terrain_mesh_.normals[v_idx * 3 + 2] = 0.0f;

            terrain_mesh_.colors[v_idx * 4 + 0] = 180;
            terrain_mesh_.colors[v_idx * 4 + 1] = 160;
            terrain_mesh_.colors[v_idx * 4 + 2] = 80;
            terrain_mesh_.colors[v_idx * 4 + 3] = 255;
        }
    }

    // 2. Индексы треугольников (против часовой стрелки при взгляде сверху +Y)
    int idx_ptr = 0;
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            unsigned short v00 = static_cast<unsigned short>(j * vx_count + i);
            unsigned short v10 = static_cast<unsigned short>(j * vx_count + (i + 1));
            unsigned short v01 = static_cast<unsigned short>((j + 1) * vx_count + i);
            unsigned short v11 = static_cast<unsigned short>((j + 1) * vx_count + (i + 1));

            terrain_mesh_.indices[idx_ptr++] = v00;
            terrain_mesh_.indices[idx_ptr++] = v01;
            terrain_mesh_.indices[idx_ptr++] = v10;

            terrain_mesh_.indices[idx_ptr++] = v10;
            terrain_mesh_.indices[idx_ptr++] = v01;
            terrain_mesh_.indices[idx_ptr++] = v11;
        }
    }

    // 3. Нормали для корректного освещения холмов и лощин
    for (int j = 0; j <= h; ++j) {
        int jm = std::max(0, j - 1);
        int jp = std::min(h, j + 1);
        for (int i = 0; i <= w; ++i) {
            int im = std::max(0, i - 1);
            int ip = std::min(w, i + 1);

            float hl = terrain_mesh_.vertices[(j * vx_count + im) * 3 + 1];
            float hr = terrain_mesh_.vertices[(j * vx_count + ip) * 3 + 1];
            float hd = terrain_mesh_.vertices[(jm * vx_count + i) * 3 + 1];
            float hu = terrain_mesh_.vertices[(jp * vx_count + i) * 3 + 1];

            Vector3 n = Vector3Normalize({hl - hr, 2.0f * cs, hd - hu});
            int v_idx = j * vx_count + i;
            terrain_mesh_.normals[v_idx * 3 + 0] = n.x;
            terrain_mesh_.normals[v_idx * 3 + 1] = n.y;
            terrain_mesh_.normals[v_idx * 3 + 2] = n.z;
        }
    }

    UploadMesh(&terrain_mesh_, true);
    mesh_uploaded_ = true;
}

Color FieldRenderer::computeCellColor(const AgroField& field, int i, int j, VisMode mode) const {
    const int w = field.getWidth();
    CellDynamic dyn = field.evaluateCell(i, j);
    float m_frost = field.frost_strips.getAt(i, j, w);
    float m_weed = field.weed_patches.getAt(i, j, w);
    float m_lodg = field.lodging_zones.getAt(i, j, w);

    switch (mode) {
        case VisMode::Realistic: {
            // Золотисто-пшеничный базовый тон почвы/стерни
            Color base = {178, 148, 72, 255};
            // Вымерзшая полоса — более тёмная открытая почва
            base = lerpColor(base, {105, 86, 62, 255}, m_frost * 0.85f);
            // Зелень сорняков
            base = lerpColor(base, {72, 135, 58, 255}, AgroMath::clampf(dyn.weed_mass * 2.2f, 0.0f, 0.75f));
            // Эффект намокания от утренней росы (потемнение поверхности)
            float wet = AgroMath::clampf((dyn.straw_moisture - 14.0f) / 18.0f, 0.0f, 1.0f);
            base = lerpColor(base, {75, 65, 45, 255}, wet * 0.35f);
            return base;
        }
        case VisMode::GrainYield: {
            float t = (dyn.grain_mass - 0.10f) / 0.45f;
            return heatRedYellowGreen(t);
        }
        case VisMode::StrawMoisture: {
            float t = (dyn.straw_moisture - 13.0f) / 18.0f;
            return heatMoisture(t);
        }
        case VisMode::GrainMoisture: {
            float t = (dyn.grain_moisture - 13.0f) / 6.0f;
            return heatMoisture(t);
        }
        case VisMode::AnomalyMasks: {
            Color c = {145, 155, 140, 255};
            if (m_frost > 0.05f) c = lerpColor(c, {55, 165, 235, 255}, m_frost);
            if (m_weed > 0.05f)  c = lerpColor(c, {60, 195, 75, 255}, m_weed * 0.8f);
            if (m_lodg > 0.05f)  c = lerpColor(c, {225, 85, 55, 255}, m_lodg * 0.8f);
            return c;
        }
    }
    return WHITE;
}

void FieldRenderer::updateColors(const AgroField& field, VisMode mode) {
    if (!mesh_uploaded_) return;

    const int w = field.getWidth();
    const int h = field.getHeight();
    const int vx_count = w + 1;

    // Предрасчёт цветов ячеек
    std::vector<Color> cell_colors(static_cast<size_t>(w * h));
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            cell_colors[static_cast<size_t>(j * w + i)] = computeCellColor(field, i, j, mode);
        }
    }

    // Усреднение в вершинах сетки
    for (int j = 0; j <= h; ++j) {
        for (int i = 0; i <= w; ++i) {
            int r = 0, g = 0, b = 0, cnt = 0;
            for (int dj = -1; dj <= 0; ++dj) {
                for (int di = -1; di <= 0; ++di) {
                    int ci = i + di;
                    int cj = j + dj;
                    if (field.inBounds(ci, cj)) {
                        Color c = cell_colors[static_cast<size_t>(cj * w + ci)];
                        r += c.r;
                        g += c.g;
                        b += c.b;
                        ++cnt;
                    }
                }
            }
            int v_idx = j * vx_count + i;
            terrain_mesh_.colors[v_idx * 4 + 0] = static_cast<unsigned char>(r / cnt);
            terrain_mesh_.colors[v_idx * 4 + 1] = static_cast<unsigned char>(g / cnt);
            terrain_mesh_.colors[v_idx * 4 + 2] = static_cast<unsigned char>(b / cnt);
            terrain_mesh_.colors[v_idx * 4 + 3] = 255;
        }
    }

    UpdateMeshBuffer(terrain_mesh_, 3, terrain_mesh_.colors,
                     terrain_mesh_.vertexCount * 4 * sizeof(unsigned char), 0);
}

void FieldRenderer::drawCropStalks(const AgroField& field) const {
    const int w = field.getWidth();
    const int h = field.getHeight();
    const float cs = field.getCellSize();

    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);

    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const CellStatic& st = field.getStaticCell(i, j);
            CellDynamic dyn = field.evaluateCell(i, j);

            // Прореживание на сильно вымерзших участках
            float density = AgroMath::clampf((dyn.grain_mass + dyn.straw_mass) / 0.85f, 0.15f, 1.0f);
            if (density < 0.22f && ((i + j) % 2 == 0)) continue;

            float cx = (static_cast<float>(i) + 0.5f) * cs;
            float cz = (static_cast<float>(j) + 0.5f) * cs;
            float base_y = st.elevation;

            // Высота и наклон при полегании
            float stalk_h = dyn.stem_height * 1.35f;
            float tilt = dyn.lodging * stalk_h * 0.75f;
            float half_w = 0.14f * cs * density;

            // Цвет колоса зависит от влажности и засорённости
            float wet = AgroMath::clampf((dyn.straw_moisture - 14.0f) / 16.0f, 0.0f, 1.0f);
            Color tip = lerpColor({238, 198, 72, 255}, {165, 145, 65, 255}, wet);
            if (dyn.weed_mass > 0.14f) {
                tip = lerpColor(tip, {85, 165, 65, 255}, 0.55f);
            }
            Color root = {130, 115, 55, 255};

            float top_x = cx + tilt;
            float top_y = base_y + stalk_h * (1.0f - 0.45f * dyn.lodging);
            float top_z = cz + tilt * 0.4f;

            // Крестообразный 3D-пучок из 2 треугольников
            rlColor4ub(root.r, root.g, root.b, 255);
            rlVertex3f(cx - half_w, base_y, cz);
            rlVertex3f(cx + half_w, base_y, cz);
            rlColor4ub(tip.r, tip.g, tip.b, 255);
            rlVertex3f(top_x, top_y, top_z);

            rlColor4ub(root.r, root.g, root.b, 255);
            rlVertex3f(cx, base_y, cz - half_w);
            rlVertex3f(cx, base_y, cz + half_w);
            rlColor4ub(tip.r, tip.g, tip.b, 255);
            rlVertex3f(top_x, top_y, top_z);
        }
    }

    rlEnd();
    rlEnableBackfaceCulling();
}

void FieldRenderer::drawSwathLine(const AgroField& field, int row_y) const {
    if (row_y < 0 || row_y >= field.getHeight()) return;

    const int w = field.getWidth();
    const float cs = field.getCellSize();
    float z = (static_cast<float>(row_y) + 0.5f) * cs;

    for (int i = 0; i < w - 1; ++i) {
        float x0 = (static_cast<float>(i) + 0.5f) * cs;
        float x1 = (static_cast<float>(i + 1) + 0.5f) * cs;
        float y0 = field.getStaticCell(i, row_y).elevation + 0.18f;
        float y1 = field.getStaticCell(i + 1, row_y).elevation + 0.18f;

        DrawLine3D({x0, y0, z}, {x1, y1, z}, {255, 65, 55, 255});
    }
}

void FieldRenderer::drawBrushHighlight(const AgroField& field, int ci, int cj, int radius) const {
    if (!field.inBounds(ci, cj)) return;

    const float cs = field.getCellSize();
    int r2 = radius * radius;

    for (int dj = -radius; dj <= radius; ++dj) {
        for (int di = -radius; di <= radius; ++di) {
            if (di * di + dj * dj > r2) continue;
            int i = ci + di;
            int j = cj + dj;
            if (!field.inBounds(i, j)) continue;

            float y = field.getStaticCell(i, j).elevation + 0.08f;
            float x0 = static_cast<float>(i) * cs;
            float x1 = x0 + cs;
            float z0 = static_cast<float>(j) * cs;
            float z1 = z0 + cs;

            Color c = (di == 0 && dj == 0) ? YELLOW : Color{255, 255, 255, 200};
            DrawLine3D({x0, y, z0}, {x1, y, z0}, c);
            DrawLine3D({x1, y, z0}, {x1, y, z1}, c);
            DrawLine3D({x1, y, z1}, {x0, y, z1}, c);
            DrawLine3D({x0, y, z1}, {x0, y, z0}, c);
        }
    }
}

void FieldRenderer::draw(const AgroField& field, bool show_stalks,
                         int swath_row_y, int hover_i, int hover_j, int brush_radius) const {
    if (!mesh_uploaded_) return;

    static Material default_mat = LoadMaterialDefault();
    DrawMesh(terrain_mesh_, default_mat, MatrixIdentity());

    if (show_stalks) {
        drawCropStalks(field);
    }

    drawSwathLine(field, swath_row_y);
    drawBrushHighlight(field, hover_i, hover_j, brush_radius);
}

bool FieldRenderer::pickCell(const AgroField& field, Ray mouse_ray, int& out_i, int& out_j) const {
    if (!mesh_uploaded_) return false;

    RayCollision hit = GetRayCollisionMesh(mouse_ray, terrain_mesh_, MatrixIdentity());
    if (!hit.hit) return false;

    const float cs = field.getCellSize();
    int i = static_cast<int>(std::floor(hit.point.x / cs));
    int j = static_cast<int>(std::floor(hit.point.z / cs));

    if (!field.inBounds(i, j)) return false;

    out_i = i;
    out_j = j;
    return true;
}