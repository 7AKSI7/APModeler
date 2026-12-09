#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "AgroField.hpp"
#include "CsvExporter.hpp"
#include <iomanip>
#include <iostream>

void printCellSummary(const AgroField& field, int i, int j, const std::string& label) {
    const CellStatic& st = field.getStaticCell(i, j);
    CellDynamic dyn = field.evaluateCell(i, j);

    std::cout << "[" << label << "] (" << i << ", " << j << ") | "
              << "z=" << std::fixed << std::setprecision(2) << st.elevation << " м | "
              << "зерно=" << std::setprecision(3) << dyn.grain_mass << " кг/м² | "
              << "солома=" << dyn.straw_mass << " кг/м² | "
              << "сорняки=" << dyn.weed_mass << " кг/м² | "
              << "W_зерна=" << std::setprecision(1) << dyn.grain_moisture << "% | "
              << "W_соломы=" << dyn.straw_moisture << "%\n";
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    AgroField field(120, 100, 1.0f);
    field.setCrop(CropType::WinterWheat);

    FieldConfig cfg;
    cfg.normal_strip_m = 50.0f;
    cfg.frost_strip_m = 30.0f;
    field.generate(cfg);

    std::cout << "=== 1. Сравнение полос и времени суток (Озимая пшеница) ===\n";
    field.time_of_day = 6.5f; // 06:30 утра
    std::cout << "\nВремя: 06:30 (утренняя роса)\n";
    printCellSummary(field, 25, 50, "Нормальная полоса ");
    printCellSummary(field, 65, 50, "Полоса вымерзания ");

    field.time_of_day = 15.0f; // 15:00 дня
    std::cout << "\nВремя: 15:00 (дневной прогрев)\n";
    printCellSummary(field, 25, 50, "Нормальная полоса ");
    printCellSummary(field, 65, 50, "Полоса вымерзания ");

    std::cout << "\n=== 2. Проверка глобального отключения и точечной правки ===\n";
    field.frost_strips.enabled = false;
    printCellSummary(field, 65, 50, "Вымерзание ВЫКЛ   ");

    field.frost_strips.enabled = true;
    field.toggleAnomalyCell(field.frost_strips, 25, 50); // точечно портим 1 клетку в норме
    printCellSummary(field, 25, 50, "Точечный очаг (25,50)");

    // Экспорт CSV в папку output/
    bool ok1 = CsvExporter::exportFullGrid(field, "output/field_1500.csv");
    bool ok2 = CsvExporter::exportSwathProfile(field, 50, "output/combine_pass_y50.csv");

    field.time_of_day = 6.5f;
    bool ok3 = CsvExporter::exportFullGrid(field, "output/field_0630.csv");

    if (ok1 && ok2 && ok3) {
        std::cout << "\nCSV-файлы сохранены в папку output/: field_0630.csv, field_1500.csv, combine_pass_y50.csv\n";
    } else {
        std::cout << "\nОшибка при сохранении CSV-файлов в папку output/\n";
    }
    return 0;
}