#pragma once

#include "AgroField.hpp"
#include <string>

namespace CsvExporter {

// Экспорт всей сетки поля (каждая строка — ячейка 1x1 м)
bool exportFullGrid(const AgroField& field, const std::string& filepath);

// Экспорт продольного профиля вдоль одного прохода комбайна (строка row_y)
bool exportSwathProfile(const AgroField& field, int row_y, const std::string& filepath);

} // namespace CsvExporter