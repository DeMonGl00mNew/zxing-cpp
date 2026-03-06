// ============================================================================
// Файл: DMDecoder.h
// Назначение: Заголовочный файл декодера DataMatrix кодов
// Описание: Объявляет функцию Decode(), которая преобразует битовую матрицу
//           в текстовые данные
// ============================================================================

/*
* Copyright 2016 Nu-book Inc.
* Copyright 2016 ZXing authors
*/
// SPDX-License-Identifier: Apache-2.0  // Лицензия Apache 2.0

#pragma once  // Директива препроцессора: предотвратить повторное включение

namespace ZXing {  // Пространство имён ZXing

// Прямые объявления классов (forward declarations)
// Не требуют полного определения, только указатели/ссылки
class DecoderResult;  // Результат декодирования (данные + метаданные)
class BitMatrix;      // Битовая матрица (нормализованный код)

namespace DataMatrix {  // Вложенное пространство имён DataMatrix

/**
* Функция декодирования DataMatrix кода.
* Параметры:
*   - bits: битовая матрица нормализованного кода (после детекции)
* Возвращает: DecoderResult с декодированными данными
*
* Процесс декодирования:
* 1. Извлечение кодовых слов из битовой матрицы (CodewordsFromBitMatrix)
* 2. Разделение на data blocks (GetDataBlocks)
* 3. Коррекция ошибок Reed-Solomon (CorrectErrors)
* 4. Парсинг битового потока (DecodedBitStreamParser::Decode)
*/
DecoderResult Decode(const BitMatrix& bits);

} // namespace DataMatrix
} // namespace ZXing
