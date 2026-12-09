#pragma once

#include "AgroField.hpp"
#include "raylib.h"

enum class VisMode {
    Realistic = 0,
    GrainYield,
    StrawMoisture,
    GrainMoisture,
    AnomalyMasks
};

class FieldRenderer {
public:
    FieldRenderer();
    ~FieldRenderer();

    // Полная перестройка геометрии (вызывать после field.generate())
    void rebuildGeometry(const AgroField& field);

    // Быстрое обновление цветов вершин (при смене времени суток, культуры, маски или режима)
    void updateColors(const AgroField& field, VisMode mode);

    // Отрисовка 3D-сцены: рельеф, стеблестой, линия прохода комбайна и курсор кисти
    void draw(const AgroField& field, bool show_stalks,
              int swath_row_y, int hover_i, int hover_j, int brush_radius) const;

    // Определение координат ячейки (i, j) под лучом мыши
    bool pickCell(const AgroField& field, Ray mouse_ray, int& out_i, int& out_j) const;

private:
    Mesh terrain_mesh_{};
    bool mesh_uploaded_ = false;
    int cached_w_ = 0;
    int cached_h_ = 0;

    void unloadMeshIfNeeded();
    Color computeCellColor(const AgroField& field, int i, int j, VisMode mode) const;
    void drawCropStalks(const AgroField& field) const;
    void drawSwathLine(const AgroField& field, int row_y) const;
    void drawBrushHighlight(const AgroField& field, int ci, int cj, int radius) const;
};