// ============================================================================
// Файл: DMDetector.h
// Назначение: Заголовочный файл детектора DataMatrix кодов
// Описание: Объявляет функцию Detect(), которая находит DataMatrix коды на
//           изображении и возвращает их в нормализованном виде
// ============================================================================

/*
* Copyright 2016 Nu-book Inc.
* Copyright 2016 ZXing authors
*/
// SPDX-License-Identifier: Apache-2.0  // Лицензия Apache 2.0

#pragma once  // Директива препроцессора: предотвратить повторное включение этого файла

#include "StdGenerator.h"  // Подключение std::generator для генератора результатов
#include "DetectorResult.h" // Подключение структуры результата детекции

namespace ZXing {  // Начало пространства имён ZXing

// Прямое объявление класса BitMatrix
// Это необходимо, так как BitMatrix используется в сигнатуре функции
// но полный заголовок не требуется (forward declaration)
class BitMatrix;

namespace DataMatrix {  // Начало вложенного пространства имён DataMatrix

// Тип DetectorResults - это генератор объектов DetectorResult
// std::generator позволяет лениво генерировать результаты (по одному за раз)
// Это экономит память, так как не нужно хранить все результаты сразу
using DetectorResults = std::generator<DetectorResult>;

// Функция Detect() - основная функция детекции DataMatrix кодов
// Параметры:
//   - image: битовая матрица (черно-белое изображение) для анализа
//   - tryHarder: флаг тщательного поиска (true = медленнее, но точнее)
//   - tryRotate: флаг поиска повёрнутых кодов (true = поиск под 4 углами)
//   - isPure: флаг "чистого" изображения (true = без искажений, быстрее)
// Возвращает: Generator<DetectorResult> - последовательность результатов детекции
//
// Алгоритм работы:
// 1. DetectPure() - быстрая детекция для чистых изображений
// 2. DetectNew() - основной алгоритм на основе трассировки рёбер
// 3. DetectOld() - классический алгоритм (fallback для tryHarder)
DetectorResults Detect(const BitMatrix& image, bool tryHarder, bool tryRotate, bool isPure);

} // namespace DataMatrix  // Конец пространства имён DataMatrix
} // namespace ZXing       // Конец пространства имён ZXing
