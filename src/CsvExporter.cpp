#include "CsvExporter.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <system_error>

namespace CsvExporter {

namespace {
bool ensureParentDirectory(const std::string& filepath) {
    std::filesystem::path path(filepath);
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return false;
    }
    return true;
}
} // namespace

bool exportFullGrid(const AgroField& field, const std::string& filepath) {
    if (!ensureParentDirectory(filepath)) return false;

    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    out << std::fixed << std::setprecision(4);
    out << "x_m,y_m,elevation_m,slope_deg,grain_kg_m2,straw_kg_m2,weed_kg_m2,"
           "total_mass_kg_m2,stem_height_m,lodging,grain_moisture_pct,straw_moisture_pct,frost_mask\n";

    const int w = field.getWidth();
    const int h = field.getHeight();
    const float cs = field.getCellSize();

    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const CellStatic& st = field.getStaticCell(i, j);
            CellDynamic dyn = field.evaluateCell(i, j);
            float x = (static_cast<float>(i) + 0.5f) * cs;
            float y = (static_cast<float>(j) + 0.5f) * cs;

            out << x << ',' << y << ','
                << st.elevation << ',' << st.slope_deg << ','
                << dyn.grain_mass << ',' << dyn.straw_mass << ',' << dyn.weed_mass << ','
                << dyn.total_mass << ',' << dyn.stem_height << ',' << dyn.lodging << ','
                << dyn.grain_moisture << ',' << dyn.straw_moisture << ','
                << field.frost_strips.getAt(i, j, w) << '\n';
        }
    }
    return true;
}

bool exportSwathProfile(const AgroField& field, int row_y, const std::string& filepath) {
    if (row_y < 0 || row_y >= field.getHeight()) return false;
    if (!ensureParentDirectory(filepath)) return false;

    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    out << std::fixed << std::setprecision(4);
    out << "x_m,elevation_m,grain_kg_m2,straw_kg_m2,weed_kg_m2,total_mass_kg_m2,"
           "grain_moisture_pct,straw_moisture_pct,frost_mask\n";

    const int w = field.getWidth();
    const float cs = field.getCellSize();

    for (int i = 0; i < w; ++i) {
        const CellStatic& st = field.getStaticCell(i, row_y);
        CellDynamic dyn = field.evaluateCell(i, row_y);
        float x = (static_cast<float>(i) + 0.5f) * cs;

        out << x << ',' << st.elevation << ','
            << dyn.grain_mass << ',' << dyn.straw_mass << ',' << dyn.weed_mass << ','
            << dyn.total_mass << ',' << dyn.grain_moisture << ','
            << dyn.straw_moisture << ',' << field.frost_strips.getAt(i, row_y, w) << '\n';
    }
    return true;
}

} // namespace CsvExporter