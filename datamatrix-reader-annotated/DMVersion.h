// ============================================================================
// Файл: DMVersion.h
// Назначение: Заголовочный файл версии DataMatrix
// Описание: Определяет класс Version, который содержит информацию о размерах,
//           структуре ECC и других параметрах различных версий DataMatrix
// ============================================================================

/*
* Copyright 2016 Nu-book Inc.
* Copyright 2016 ZXing authors
*/
// SPDX-License-Identifier: Apache-2.0  // Лицензия Apache 2.0

#pragma once  // Директива препроцессора: предотвратить повторное включение

namespace ZXing::DataMatrix {  // Пространство имён ZXing::DataMatrix

/**
* Класс Version инкапсулирует информацию о конкретной версии DataMatrix.
* Каждая версия соответствует определённому размеру символа (height x width).
*
* DataMatrix имеет 48 версий:
* - Версии 1-24: Квадратные символы (10x10 до 144x144)
* - Версии 25-30: Прямоугольные символы (8x18, 8x32, и т.д.)
* - Версии 31-48: DMRE (Data Matrix Rectangular Extended)
*
* Информация о версии включает:
* - Размеры символа (в модулях)
* - Размеры data блоков
* - Параметры ECC (Error Correction) блоков
*/
class Version
{
public:
    /**
    * Структура ECBlocks инкапсулирует параметры error correction блоков
    * для одной версии символа.
    *
    * Большинство версий используют блоки разного размера внутри одной версии,
    * поэтому эта структура содержит параметры для каждого набора блоков.
    * Также хранит количество error correction codewords на блок (одинаково
    * для всех блоков внутри одной версии).
    */
    struct ECBlocks
    {
        int codewordsPerBlock;  // Количество EC codewords на блок

        /**
        * Структура для параметров одного error correction блока.
        * Включает количество data codewords и количество использований блока.
        */
        struct
        {
            int count;          // Сколько раз используется этот тип блока
            int dataCodewords;  // Количество data codewords в блоке
        } const blocks[2];      // Массив из 2 типов блоков (может быть 1 или 2 типа)

        /**
        * Подсчёт общего количества блоков.
        * Возвращает: sum(blocks[0].count + blocks[1].count)
        */
        int numBlocks() const { return blocks[0].count + blocks[1].count; }

        /**
        * Подсчёт общего количества data codewords.
        * Возвращает: (blocks[0].count * (data + EC)) + (blocks[1].count * (data + EC))
        */
        int totalDataCodewords() const
        {
            return blocks[0].count * (blocks[0].dataCodewords + codewordsPerBlock) +
                   blocks[1].count * (blocks[1].dataCodewords + codewordsPerBlock);
        }
    };

    // ========================================================================
    // ПОЛЯ КЛАССА VERSION
    // ========================================================================
    
    const int versionNumber;    // Номер версии (1-48)
    const int symbolHeight;     // Высота символа в модулях (8-144)
    const int symbolWidth;      // Ширина символа в модулях (8-144)
    const int dataBlockHeight;  // Высота одного data блока (без ECC)
    const int dataBlockWidth;   // Ширина одного data блока (без ECC)
    const ECBlocks ecBlocks;    // Параметры error correction блоков

    /**
    * Подсчёт общего количества codewords.
    * Возвращает: общее количество codewords (data + error correction)
    */
    int totalCodewords() const { return ecBlocks.totalDataCodewords(); }
    
    /**
    * Вычисление ширины data области (без alignment patterns).
    * Возвращает: (symbolWidth / dataBlockWidth) * dataBlockWidth
    * Это ширина data области за вычетом alignment patterns
    */
    int dataWidth() const { return (symbolWidth / dataBlockWidth) * dataBlockWidth; }
    
    /**
    * Вычисление высоты data области (без alignment patterns).
    * Возвращает: (symbolHeight / dataBlockHeight) * dataBlockHeight
    */
    int dataHeight() const { return (symbolHeight / dataBlockHeight) * dataBlockHeight; }
    
    /**
    * Проверка на DMRE (Data Matrix Rectangular Extended).
    * Возвращает: true если версия 31-48 (DMRE по ISO 21471:2020)
    */
    bool isDMRE() const { return versionNumber >= 31 && versionNumber <= 48; }
};

/**
* Поиск версии DataMatrix по размерам символа.
* Параметры:
*   - height: количество строк в модулях
*   - width: количество столбцов в модулях
* Возвращает: Указатель на Version для данных размеров или nullptr если невалидно
*
* Пример:
*   VersionForDimensions(10, 10) -> версия 1 (10x10 модулей)
*   VersionForDimensions(144, 144) -> версия 24 (144x144 модулей)
*   VersionForDimensions(8, 48) -> версия 31 (DMRE 8x48)
*/
const Version* VersionForDimensions(int height, int width);

/**
* Шаблонная функция для получения версии из матрицы.
* Параметры:
*   - mat: матрица (BitMatrix или подобный тип с методами height()/width())
* Возвращает: Version для размеров матрицы
*
* Это удобная обёртка над VersionForDimensions() для работы с матрицами.
*/
template<typename MAT>
const Version* VersionForDimensionsOf(const MAT& mat)
{
    // Вызов VersionForDimensions с размерами матрицы
    return VersionForDimensions(mat.height(), mat.width());
}

} // namespace ZXing::DataMatrix  // Конец пространства имён

// ============================================================================
// ТАБЛИЦА ВЕРСИЙ DATA MATRIX (ISO 16022:2006, Table 7):
//
// Вер | Размер  | Data  | ECC  | Всего | Блоки
//     | (модули)| слова | слова | слова | (data+ECC)
// ----+---------+-------+------+-------+------------------
// 1   | 10x10   | 3     | 5    | 5     | 1x(3+5)
// 2   | 12x12   | 5     | 7    | 7     | 1x(5+7)
// 3   | 14x14   | 8     | 10   | 10    | 1x(8+10)
// 4   | 16x16   | 12    | 12   | 12    | 1x(12+12)
// 5   | 18x18   | 18    | 14   | 14    | 1x(18+14)
// 6   | 20x20   | 22    | 18   | 18    | 1x(22+18)
// 7   | 22x22   | 30    | 20   | 20    | 1x(30+20)
// 8   | 24x24   | 36    | 24   | 24    | 1x(36+24)
// 9   | 26x26   | 44    | 28   | 28    | 1x(44+28)
// 10  | 32x32   | 62    | 36   | 36    | 1x(62+36)
// 11  | 36x36   | 86    | 42   | 42    | 1x(86+42)
// 12  | 40x40   | 114   | 48   | 48    | 1x(114+48)
// 13  | 44x44   | 144   | 56   | 56    | 1x(144+56)
// 14  | 48x48   | 174   | 68   | 68    | 1x(174+68)
// 15  | 52x52   | 204   | 42   | 84    | 2x(102+42)
// 16  | 64x64   | 280   | 56   | 112   | 2x(140+56)
// 17  | 72x72   | 368   | 36   | 144   | 4x(92+36)
// 18  | 80x80   | 456   | 48   | 192   | 4x(114+48)
// 19  | 88x88   | 576   | 56   | 224   | 4x(144+56)
// 20  | 96x96   | 696   | 68   | 272   | 4x(174+68)
// 21  | 104x104 | 816   | 56   | 336   | 6x(136+56)
// 22  | 120x120 | 1050  | 68   | 420   | 6x(175+68)
// 23  | 132x132 | 1304  | 62   | 496   | 8x(163+62)
// 24  | 144x144 | 1558  | 62   | 624   | 8x(156+62) + 2x(155+62)
//
// Прямоугольные (Rectangular):
// 25  | 8x18    | 5     | 7    | 7     | 1x(5+7)
// 26  | 8x32    | 10    | 11   | 11    | 1x(10+11)
// 27  | 12x26   | 16    | 14   | 14    | 1x(16+14)
// 28  | 12x36   | 22    | 18   | 18    | 1x(22+18)
// 29  | 16x36   | 32    | 24   | 24    | 1x(32+24)
// 30  | 16x48   | 49    | 28   | 28    | 1x(49+28)
//
// DMRE (Data Matrix Rectangular Extended, ISO 21471:2020):
// 31  | 8x48    | 18    | 15   | 15    | 1x(18+15)
// 32  | 8x64    | 24    | 18   | 18    | 1x(24+18)
// ... (и так далее до версии 48)
// ============================================================================
