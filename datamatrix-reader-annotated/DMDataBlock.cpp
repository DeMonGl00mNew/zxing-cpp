// ============================================================================
// Файл: DMDataBlock.cpp
// Назначение: Разделение кодовых слов на блоки данных
// Описание: Реализует алгоритм разделения raw codewords на data blocks
//           согласно ISO 16022:2006 (таблицы ECC)
// ============================================================================

/*
* Copyright 2016 Nu-book Inc.
* Copyright 2016 ZXing authors
* Copyright 2023 Axel Waggershauser
*/
// SPDX-License-Identifier: Apache-2.0

#include "DMDataBlock.h"  // Заголовочный файл с объявлениями структур

// Подключение необходимых заголовочных файлов
#include "ByteArray.h"     // Массив байтов (кодовые слова)
#include "DMVersion.h"     // Версии DataMatrix (информация об ECC блоках)
#include "ZXAlgorithms.h"  // Вспомогательные алгоритмы (Size, TransformReduce)

#include <vector>          // std::vector для динамических массивов

namespace ZXing::DataMatrix {  // Пространство имён ZXing::DataMatrix

// ============================================================================
// GET DATA BLOCKS - Разделение на блоки данных
// ============================================================================

/**
* Разделение raw кодовых слов на блоки данных для коррекции ошибок.
*
* Параметры:
*   - rawCodewords: все кодовые слова (data + error correction)
*   - version: версия DataMatrix (содержит информацию об ECC блоках)
*   - fix259: флаг special fix для версии 144x144 (issue #259)
*
* Возвращает: std::vector<DataBlock> с разделёнными данными
*
* Алгоритм следует ISO 16022:2006:
* 1. Определение количества блоков из версии
* 2. Создание DataBlock структур с нужными размерами
* 3. Де-интерливинг: чередование data байтов из разных блоков
* 4. Де-интерлеaving: чередование error correction байтов
*
* Примечание: В некоторых версиях (144x144) последние блоки имеют на
* 1 байт меньше данных, чем остальные блоки.
*/
std::vector<DataBlock> GetDataBlocks(const ByteArray& rawCodewords,
                                      const Version& version,
                                      bool fix259)
{
    // ========================================================================
    // ЭТАП 1: ПОДГОТОВКА БЛОКОВ
    // ========================================================================
    
    // Получение информации о ECC блоках из версии
    // ecBlocks содержит:
    //   - numBlocks(): общее количество блоков
    //   - blocks: массив структур с количеством data codewords в каждом блоке
    //   - codewordsPerBlock: количество error correction codewords на блок
    auto& ecBlocks = version.ecBlocks;
    
    // Подсчёт общего количества результирующих блоков
    const int numResultBlocks = ecBlocks.numBlocks();
    
    // Создание вектора результатов с резервированием памяти
    // reserve() предотвращает множественные реаллокации
    std::vector<DataBlock> result;
    result.reserve(numResultBlocks);
    
    // Создание DataBlock объектов для каждого EC блока
    // Каждый блок имеет:
    //   - numDataCodewords: количество data байтов
    //   - codewords: массив байтов (data + error correction)
    for (auto& ecBlock : ecBlocks.blocks) {
        for (int i = 0; i < ecBlock.count; i++) {
            // Создание блока с нужными размерами
            result.push_back({
                ecBlock.dataCodewords,  // Количество data байтов
                ByteArray(ecBlocks.codewordsPerBlock + ecBlock.dataCodewords)
                // Общий размер = data + error correction
            });
        }
    }

    // ========================================================================
    // ЭТАП 2: ВЫЧИСЛЕНИЕ РАЗМЕРОВ
    // ========================================================================
    
    // Общий размер каждого блока (data + error correction)
    // Все блоки имеют одинаковый общий размер
    const int numCodewords = Size(result[0].codewords);
    
    // Количество data codewords в каждом блоке
    // Это базовое количество (некоторые блоки могут иметь на 1 меньше)
    const int numDataCodewords = numCodewords - ecBlocks.codewordsPerBlock;

    // ========================================================================
    // ЭТАП 3: ДЕ-ИНТЕРЛИВИНГ DATA БАЙТОВ
    // ========================================================================
    // Raw codewords хранятся в интерливленном формате:
    // [D1B1, D1B2, ..., D1BN, D2B1, D2B2, ..., D2BN, ...]
    // где D1B1 = data byte 1 block 1
    // Нужно восстановить оригинальные блоки
    
    // Смещение в массиве rawCodewords
    int rawCodewordsOffset = 0;
    
    // Заполнение всех data байтов кроме последнего
    // Последний байт обрабатывается отдельно (может отличаться для некоторых блоков)
    for (int i = 0; i < numDataCodewords - 1; i++) {
        // Проход по всем блокам
        for (int j = 0; j < numResultBlocks; j++) {
            // Копирование i-го data байта в j-й блок
            result[j].codewords[i] = rawCodewords[rawCodewordsOffset++];
        }
    }

    // ========================================================================
    // ЭТАП 4: ЗАПОЛНЕНИЕ ПОСЛЕДНИХ DATA БАЙТОВ
    // ========================================================================
    // Для версии 144x144 (version 24) только первые 8 блоков имеют
    // полное количество data байтов, остальные на 1 байт меньше
    
    // Проверка на версию 144x144
    const bool size144x144 = version.symbolHeight == 144;
    
    // Количество блоков с полным размером (на 1 байт больше)
    // Для 144x144 это 8 блоков, для остальных - все блоки
    const int numLongerBlocks = size144x144 ? 8 : numResultBlocks;
    
    // Заполнение последнего data байта в более длинных блоках
    for (int j = 0; j < numLongerBlocks; j++) {
        result[j].codewords[numDataCodewords - 1] = rawCodewords[rawCodewordsOffset++];
    }

    // ========================================================================
    // ЭТАП 5: ДЕ-ИНТЕРЛИВИНГ ERROR CORRECTION БАЙТОВ
    // ========================================================================
    // Error correction байты также интерливлены и требуют разделения
    
    // Заполнение error correction байтов
    for (int i = numDataCodewords; i < numCodewords; i++) {
        // Проход по всем блокам
        for (int j = 0; j < numResultBlocks; j++) {
            // Вычисление индекса блока с учётом fix259
            // Для 144x144 блоки EC смещены на 8 позиций
            int jOffset = size144x144 && fix259 ? (j + 8) % numResultBlocks : j;
            
            // Вычисление индекса байта с учётом special fix
            // Для блоков 9-15 индекс смещён на 1
            int iOffset = size144x144 && jOffset > 7 ? i - 1 : i;
            
            // Копирование EC байта в соответствующий блок
            result[jOffset].codewords[iOffset] = rawCodewords[rawCodewordsOffset++];
        }
    }

    // ========================================================================
    // ЭТАП 6: ПРОВЕРКА КОРРЕКТНОСТИ
    // ========================================================================
    // Все raw codewords должны быть распределены
    
    // Проверка: все ли raw codewords были использованы
    if (rawCodewordsOffset != Size(rawCodewords))
        return {};  // Возврат пустого вектора (ошибка распределения)

    // Возврат заполненных блоков данных
    return result;
}

} // namespace ZXing::DataMatrix

// ============================================================================
// ПРИМЕР РАЗДЕЛЕНИЯ НА БЛОКИ:
//
// Для DataMatrix версии 12 (26x26 модулей):
// - Всего codewords: 62
// - Data codewords: 36
// - Error correction codewords: 26
// - Количество блоков: 1
// - Результат: 1 блок с 36 data + 26 EC = 62 байта
//
// Для DataMatrix версии 24 (144x144 модулей):
// - Всего codewords: 3666
// - Data codewords: 2918
// - Error correction codewords: 748
// - Количество блоков: 16
// - Результат:
//   * Блоки 0-7: 183 data + 47 EC = 230 байт
//   * Блоки 8-15: 182 data + 47 EC = 229 байт
//
// ИНТЕРЛИВИНГ:
// Raw данные хранятся как:
// [D0B0, D0B1, ..., D0B15, D1B0, D1B1, ..., D1B15, ...]
// Где D0B0 = data byte 0 block 0
//
// После де-интерливинга:
// Block 0: [D0B0, D1B0, D2B0, ..., EC0B0, EC1B0, ...]
// Block 1: [D0B1, D1B1, D2B1, ..., EC0B1, EC1B1, ...]
// ============================================================================
