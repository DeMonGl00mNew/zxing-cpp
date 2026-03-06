// ============================================================================
// Файл: DMDecoder.cpp (Аннотированная версия с ключевыми функциями)
// Назначение: Декодирование DataMatrix кодов из битовой матрицы в текст
// Описание: Содержит DecodedBitStreamParser для парсинга битов и
//           Reed-Solomon декодер для коррекции ошибок
// ============================================================================

/*
* Copyright 2016 Nu-book Inc.
* Copyright 2016 ZXing authors
*/
// SPDX-License-Identifier: Apache-2.0

#include "DMDecoder.h"           // Объявление функции Decode()

// Подключение необходимых заголовочных файлов
#include "Barcode.h"             // Структуры штрихкодов
#include "BitMatrix.h"           // Битовая матрица
#include "BitSource.h"           // Побитовое чтение байтов
#include "ByteArray.h"           // Массив байтов (кодовые слова)
#include "DMBitLayout.h"         // Раскладка битов в матрице
#include "DMDataBlock.h"         // Разделение на блоки данных
#include "DMVersion.h"           // Версии DataMatrix (размеры, ECC)
#include "DecoderResult.h"       // Результат декодирования
#include "GenericGF.h"           // Поля Галуа для Reed-Solomon
#include "ReedSolomonDecoder.h"  // Декодер Рида-Соломона
#include "ZXAlgorithms.h"        // Вспомогательные алгоритмы
#include "ZXTestSupport.h"       // Поддержка тестирования

#include <algorithm>             // Алгоритмы STL
#include <array>                 // std::array
#include <optional>              // std::optional
#include <string>                // std::string
#include <utility>               // std::move, std::exchange
#include <vector>                // std::vector

namespace ZXing::DataMatrix {  // Пространство имён ZXing::DataMatrix

// ============================================================================
// ЧАСТЬ 1: DECODEDBITSTREAMPARSER - Парсинг битового потока
// ============================================================================
/**
* Пространство имён для парсера битового потока.
* Преобразует кодовые слова (байты) в текстовую строку.
* Поддерживает различные режимы кодирования: ASCII, C40, Text, Base256 и др.
*/
namespace DecodedBitStreamParser {

// Таблицы символов для различных режимов кодирования
// См. ISO 16022:2006, Annex C Table C.1

/**
* Базовый набор символов C40 (40 символов).
* Используется для кодирования заглавных букв, цифр и пробелов.
* '*' - placeholder для shift значений (0, 1, 2)
*/
static constexpr std::array C40_BASIC_SET_CHARS = {
    '*', '*', '*', ' ', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
    'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z'
};

/**
* Набор символов Shift 2 для режима C40.
* Специальные символы и знаки препинания.
*/
static constexpr std::array C40_SHIFT2_SET_CHARS = {
    '!', '"', '#', '$', '%', '&', '\'', '(', ')', '*',  '+', ',', '-', '.',
    '/', ':', ';', '<', '=', '>', '?',  '@', '[', '\\', ']', '^', '_',
    (char)29  // FNC1 -> ASCII 29 (<GS>)
};

/**
* Базовый набор символов Text.
* Аналогичен C40, но для строчных букв.
*/
static constexpr std::array TEXT_BASIC_SET_CHARS = {
    '*', '*', '*', ' ', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
    'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n',
    'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z'
};

// Shift 2 для Text идентичен C40
#define TEXT_SHIFT2_SET_CHARS C40_SHIFT2_SET_CHARS

/**
* Набор символов Shift 3 для режима Text.
* Расширенные символы (заглавные буквы, спецсимволы).
*/
static constexpr std::array TEXT_SHIFT3_SET_CHARS = {
    '`', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N',
    'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '{', '|', '}',
    '~', (char)127
};

/**
* Структура для обработки Upper Shift (расширенный ASCII).
* Добавляет 128 к следующему символу, если флаг set = true.
*/
struct Shift128
{
    bool set = false;  // Флаг активности
    
    // Оператор () для вызова как функции
    // Возвращает символ + 128 если set = true, иначе просто символ
    char operator()(int val) {
        return static_cast<char>(val + std::exchange(set, false) * 128);
    }
    // std::exchange(set, false) устанавливает set в false и возвращает старое значение
};

/**
* Парсинг ECI (Extended Channel Interpretation) значения.
* ECI позволяет переключать кодировки (например, UTF-8, CP437 и др.).
* См. ISO 16022:2006, 5.4.1, Table 6
*/
static ECI ParseECIValue(BitSource& bits)
{
    // Чтение первого байта
    int firstByte = bits.readBits(8);
    
    // 1 байт: значения 0-127 -> ECI 0-126
    if (firstByte <= 127)
        return ECI(firstByte - 1);

    // 2 байта: значения 128-191 -> ECI 127-16255
    int secondByte = bits.readBits(8);
    if (firstByte <= 191)
        return ECI((firstByte - 128) * 254 + 127 + secondByte - 1);

    // 3 байта: значения 192-255 -> ECI 16256-999999
    int thirdByte = bits.readBits(8);
    return ECI((firstByte - 192) * 64516 + 16383 + (secondByte - 1) * 254 + thirdByte - 1);
}

/**
* Парсинг Structured Append информации.
* Structured Append позволяет разделить большой код на несколько меньших.
* См. ISO 16022:2006, 5.6
*/
static void ParseStructuredAppend(BitSource& bits, StructuredAppendInfo& sai)
{
    // Чтение индикатора последовательности (8 бит)
    int symbolSequenceIndicator = bits.readBits(8);
    
    // Верхние 4 бита = индекс (0-15)
    sai.index = symbolSequenceIndicator >> 4;
    
    // Нижние 4 бита = количество (2-16, 17 = невалидно)
    sai.count = 17 - (symbolSequenceIndicator & 0x0F);

    // Проверка валидности: count не может быть 17 или меньше index
    if (sai.count == 17 || sai.count <= sai.index)
        sai.count = 0;  // Помечаем как неизвестное количество

    // Чтение идентификатора файла (2 байта)
    int fileId1 = bits.readBits(8);
    int fileId2 = bits.readBits(8);

    // Преобразование в строку (base 256)
    sai.id = std::to_string((fileId1 << 8) | fileId2);
}

/**
* Декодирование следующей тройки символов (C40/Text/AnsiX12).
* 3 символа кодируются в 16 битах как: (1600*C1) + (40*C2) + C3 + 1
* Возвращает: optional массив из 3 значений или пустой optional если конец
*/
std::optional<std::array<int, 3>> DecodeNextTriple(BitSource& bits)
{
    // Проверка: осталось ли хотя бы 2 байта (16 бит)
    if (bits.available() < 16)
        return {};  // Конец данных
    
    // Чтение первого байта
    int firstByte = bits.readBits(8);
    
    // Проверка на unlatch codeword (254 = выход из режима)
    if (firstByte == 254)
        return {};

    // Чтение второго байта и вычисление полного 16-битного значения
    int fullBitValue = (firstByte << 8) + bits.readBits(8) - 1;
    
    // Разложение на 3 компонента:
    // C1 = fullBitValue / 1600 (старший символ)
    int a = fullBitValue / 1600;
    fullBitValue -= a * 1600;  // Остаток
    
    // C2 = остаток / 40 (средний символ)
    int b = fullBitValue / 40;
    
    // C3 = остаток % 40 (младший символ)
    int c = fullBitValue - b * 40;

    // Возврат массива из 3 значений
    return {{a, b, c}};
}

// Перечисление режимов кодирования C40 и Text
enum class Mode {C40, TEXT};

/**
* Декодирование сегмента C40 или Text.
* Параметры:
*   - bits: источник битов для чтения
*   - result: выходной буфер результата
*   - mode: режим (C40 или TEXT)
*/
static void DecodeC40OrTextSegment(BitSource& bits, Content& result, Mode mode)
{
    Shift128 upperShift;  // Обработчик Upper Shift
    int shift = 0;        // Текущее состояние shift (0-3)

    // Выбор таблиц символов в зависимости от режима
    auto& BASIC_SET_CHARS = mode == Mode::C40 ? C40_BASIC_SET_CHARS : TEXT_BASIC_SET_CHARS;
    auto& SHIFT_SET_CHARS = mode == Mode::C40 ? C40_SHIFT2_SET_CHARS : TEXT_SHIFT2_SET_CHARS;

    // Цикл декодирования троек символов
    while (auto triple = DecodeNextTriple(bits)) {
        // Перебор всех трёх значений из тройки
        for (int cValue : *triple) {
            // Обработка в зависимости от состояния shift
            switch (std::exchange(shift, 0)) {  // Сброс shift в 0
            case 0:  // Базовый режим
                if (cValue < 3)
                    shift = cValue + 1;  // Переход в режим shift 1-3
                else if (cValue < Size(BASIC_SET_CHARS))
                    // Базовый символ из таблицы
                    result.push_back(upperShift(BASIC_SET_CHARS[cValue]));
                else
                    throw FormatError("invalid value in C40 or Text segment");
                break;
            
            case 1:  // Shift 1: прямой ASCII (0-127)
                result.push_back(upperShift(cValue));
                break;
            
            case 2:  // Shift 2: специальные символы
                if (cValue < Size(SHIFT_SET_CHARS))
                    result.push_back(upperShift(SHIFT_SET_CHARS[cValue]));
                else if (cValue == 30)  // Upper Shift (добавить 128 к следующему)
                    upperShift.set = true;
                else
                    throw FormatError("invalid value in C40 or Text segment");
                break;
            
            case 3:  // Shift 3: расширенные символы
                if (mode == Mode::C40)
                    // C40: строчные буквы (cValue + 96)
                    result.push_back(upperShift(cValue + 96));
                else if (cValue < Size(TEXT_SHIFT3_SET_CHARS))
                    // Text: символы из таблицы shift 3
                    result.push_back(upperShift(TEXT_SHIFT3_SET_CHARS[cValue]));
                else
                    throw FormatError("invalid value in C40 or Text segment");
                break;
            
            default:
                throw FormatError("invalid value in C40 or Text segment");
            }
        }
    }
}

/**
* Декодирование сегмента ANSI X12.
* Используется в EDI (Electronic Data Interchange).
* См. ISO 16022:2006, 5.2.7
*/
static void DecodeAnsiX12Segment(BitSource& bits, Content& result)
{
    // Цикл декодирования троек
    while (auto triple = DecodeNextTriple(bits)) {
        for (int cValue : *triple) {
            // Символы сегмента X12:
            // 0=<CR>, 1=*, 2=>, 3=пробел
            static const char segChars[4] = {'\r', '*', '>', ' '};
            
            if (cValue < 0)
                throw FormatError("invalid value in AnsiX12 segment");
            else if (cValue < 4)
                // Символы управления X12
                result.push_back(segChars[cValue]);
            else if (cValue < 14)  // 0-9 (ASCII 48-57)
                result.push_back((char)(cValue + 44));  // 4+44=48='0'
            else if (cValue < 40)  // A-Z (ASCII 65-90)
                result.push_back((char)(cValue + 51));  // 14+51=65='A'
            else
                throw FormatError("invalid value in AnsiX12 segment");
        }
    }
}

/**
* Декодирование сегмента EDIFACT.
* Используется в EDI. 4 символа кодируются в 24 битах (6 бит на символ).
* См. ISO 16022:2006, 5.2.8
*/
static void DecodeEdifactSegment(BitSource& bits, Content& result)
{
    // Цикл пока есть хотя бы 24 бита (4 символа по 6 бит)
    while (bits.available() >= 24) {
        // Декодирование 4 символов
        for (int i = 0; i < 4; i++) {
            // Чтение 6 бит
            char edifactValue = bits.readBits(6);

            // Проверка на unlatch символ (0x1F = 011111)
            if (edifactValue == 0x1F) {
                // Чтение оставшихся битов в байте (выравнивание)
                if (bits.bitOffset())
                    bits.readBits(8 - bits.bitOffset());
                return;  // Конец EDIFACT сегмента
            }

            // Добавление ведущих битов '01' если 6-й бит = 0
            // ASCII символы EDIFACT имеют диапазон 64-95 (@-_)
            if ((edifactValue & 0x20) == 0)  // 6-й бит = 0
                edifactValue |= 0x40;        // Добавить '01' в старшие биты
            
            result.push_back(edifactValue);
        }
    }
}

/**
* Де-рандомизация Base256 состояния.
* Base256 данные рандомизируются для избежания паттернов Finder Pattern.
* См. ISO 16022:2006, Annex B, B.2
*/
static int Unrandomize255State(int randomizedBase256Codeword,
                                int base256CodewordPosition)
{
    // Вычисление псевдослучайного числа на основе позиции
    // Формула: ((149 * position) % 255) + 1
    int pseudoRandomNumber = ((149 * base256CodewordPosition) % 255) + 1;
    
    // Вычитание псевдослучайного числа из рандомизированного значения
    int tempVariable = randomizedBase256Codeword - pseudoRandomNumber;
    
    // Возврат в диапазон 0-255 (если отрицательное, добавляем 256)
    return tempVariable >= 0 ? tempVariable : tempVariable + 256;
}

/**
* Декодирование сегмента Base256.
* Используется для двоичных данных (любые байты 0-255).
* См. ISO 16022:2006, 5.2.9
*/
static void DecodeBase256Segment(BitSource& bits, Content& result)
{
    // Определение длины сегмента Base256
    int codewordPosition = 1 + bits.byteOffset();  // Позиция 1-indexed
    
    // Чтение первого байта длины (с де-рандомизацией)
    int d1 = Unrandomize255State(bits.readBits(8), codewordPosition++);
    int count;  // Количество байтов данных
    
    // Интерпретация длины:
    if (d1 == 0)  // 0 = читать до конца символа
        count = bits.available() / 8;
    else if (d1 < 250)  // 1-249 = прямая длина
        count = d1;
    else  // 250-255 = 2-байтная длина: 250*(d1-249) + d2
        count = 250 * (d1 - 249) + Unrandomize255State(bits.readBits(8), codewordPosition++);

    // Проверка на отрицательную длину (защита от ошибок)
    if (count < 0)
        throw FormatError("invalid count in Base256 segment");

    // Резервирование памяти в результате
    result.reserve(count);
    
    // Чтение байтов данных (с де-рандомизацией)
    for (int i = 0; i < count; i++) {
        result.push_back(Unrandomize255State(bits.readBits(8), codewordPosition++));
    }
}

/**
* Основная функция парсинга битового потока.
* Параметры:
*   - bytes: кодовые слова (байты) из DataMatrix
*   - isDMRE: флаг Data Matrix Rectangular Extended
* Возвращает: DecoderResult с декодированным текстом и метаданными
*/
ZXING_EXPORT_TEST_ONLY
DecoderResult Decode(ByteArray&& bytes, const bool isDMRE)
{
    // Создание источника битов из байтов
    BitSource bits(bytes);
    
    // Буфер результата (текст + метаданные)
    Content result;
    
    // Переменная для хранения ошибок (продолжаем декодирование при ошибках)
    Error error;
    
    // Инициализация символогии: 'd' = DataMatrix, '1' = ECC200, '3' = версия
    result.symbology = {'d', '1', 3};
    
    // Трейлер результата (добавляется в конец)
    std::string resultTrailer;

    // Информация Structured Append
    struct StructuredAppendInfo sai;
    bool readerInit = false;       // Флаг инициализации считывателя
    bool firstCodeword = true;     // Флаг первого кодового слова
    bool done = false;             // Флаг завершения декодирования
    int firstFNC1Position = 1;     // Позиция первого FNC1
    Shift128 upperShift;           // Upper Shift обработчик

    // Лямбда для установки ошибки (сохраняем только первую)
    auto setError = [&error](Error&& e) {
        if (!error)
            error = std::move(e);  // Сохранение только первой ошибки
    };

    // Основной цикл декодирования (ISO 16022:2006, 5.2.3)
    try {
        // Чтение байтов пока не done и есть хотя бы 8 бит
        while (!done && bits.available() >= 8) {
            // Чтение следующего байта (кодового слова)
            int oneByte = bits.readBits(8);
            
            // Интерпретация байта в зависимости от значения
            switch (oneByte) {
            case 0:  // 0 = невалидное кодовое слово
                setError(FormatError("invalid 0 code word"));
                break;
            
            case 129:  // 129 = Pad (заполнитель)
                done = true;  // Завершение декодирования
                break;
            
            case 230:  // 230 = C40 режим
                DecodeC40OrTextSegment(bits, result, Mode::C40);
                break;
            
            case 231:  // 231 = Base256 режим
                DecodeBase256Segment(bits, result);
                break;
            
            case 232:  // 232 = FNC1
                // FNC1 может быть первым или вторым кодовым словом
                if (bits.byteOffset() == firstFNC1Position)
                    result.symbology.modifier = '2';  // GS1 код
                else if (bits.byteOffset() == firstFNC1Position + 1)
                    result.symbology.modifier = '3';  // AIM код
                else
                    result.push_back((char)29);  // <GS> разделитель
                break;
            
            case 233:  // 233 = Structured Append
                if (!firstCodeword)
                    setError(FormatError("structured append tag must be first code word"));
                ParseStructuredAppend(bits, sai);
                firstFNC1Position = 5;  // FNC1 может быть на позиции 5
                break;
            
            case 234:  // 234 = Reader Programming (инициализация)
                if (!firstCodeword)
                    setError(FormatError("reader programming tag must be first code word"));
                readerInit = true;
                break;
            
            case 235:  // 235 = Upper Shift (Extended ASCII)
                upperShift.set = true;  // Следующий символ + 128
                break;
            
            case 236:  // 236 = ISO 15434 Macro "05"
                result.append("[)>\x1E" "05\x1D");  // Заголовок макроса
                resultTrailer.insert(0, "\x1E\x04");  // Трейлер
                break;
            
            case 237:  // 237 = ISO 15434 Macro "06"
                result.append("[)>\x1E" "06\x1D");
                resultTrailer.insert(0, "\x1E\x04");
                break;
            
            case 238:  // 238 = ANSI X12 режим
                DecodeAnsiX12Segment(bits, result);
                break;
            
            case 239:  // 239 = Text режим
                DecodeC40OrTextSegment(bits, result, Mode::TEXT);
                break;
            
            case 240:  // 240 = EDIFACT режим
                DecodeEdifactSegment(bits, result);
                break;
            
            case 241:  // 241 = ECI (смена кодировки)
                result.switchEncoding(ParseECIValue(bits));
                break;
            
            default:  // ASCII данные
                if (oneByte <= 128) {  // 1-128: ASCII (значение - 1)
                    result.push_back(upperShift(oneByte) - 1);
                } else if (oneByte <= 229) {  // 130-229: 2-значные цифры
                    result.append(ToString(oneByte - 130, 2));  // 00-99
                } else if (oneByte >= 242) {  // 242-253: зарезервировано
                    // Обработка unlatch (254) в конце данных
                    if (oneByte == 254 && bits.available() == 0)
                        break;
                    setError(FormatError("invalid code word"));
                }
                // 230-241 уже обработаны выше
            }
            
            firstCodeword = false;  // Первое кодовое слово прочитано
        }
    } catch (Error e) {
        setError(std::move(e));  // Перехват и сохранение ошибки
    }

    // Добавление трейлера (для макросов)
    result.append(resultTrailer);
    
    // Установка флага AI (Application Identifier) для GS1
    result.symbology.aiFlag = result.symbology.modifier == '2' ? AIFlag::GS1 : AIFlag::None;
    
    // Коррекция модификатора для DMRE (Rectangular Extended)
    result.symbology.modifier += isDMRE * 6;

    // Возврат результата с метаданными
    return DecoderResult(std::move(result))
        .setError(std::move(error))
        .setStructuredAppend(sai)
        .setReaderInit(readerInit);
}

} // namespace DecodedBitStreamParser

// ============================================================================
// ЧАСТЬ 2: CORRECTION ERRORS - Коррекция ошибок Reed-Solomon
// ============================================================================

/**
* Коррекция ошибок с использованием алгоритма Рида-Соломона.
* Параметры:
*   - codewordBytes: массив байтов (data + error correction)
*   - numDataCodewords: количество data кодовых слов
* Возвращает: false если коррекция не удалась
*/
static bool CorrectErrors(ByteArray& codewordBytes, int numDataCodewords)
{
    // Конвертация байтов в целые числа (требуется для Reed-Solomon)
    std::vector<int> codewordsInts(codewordBytes.begin(), codewordBytes.end());
    
    // Вычисление количества error correction кодовых слов
    int numECCodewords = Size(codewordBytes) - numDataCodewords;

    // Вызов декодера Рида-Соломона
    // GenericGF::DataMatrixField256() = поле Галуа GF(256) для DataMatrix
    if (!ReedSolomonDecode(GenericGF::DataMatrixField256(),
                           codewordsInts, numECCodewords))
        return false;  // Ошибка коррекции

    // Копирование исправленных data байтов обратно
    // Error correction байты не копируем (они не нужны)
    std::copy_n(codewordsInts.begin(), numDataCodewords, codewordBytes.begin());

    return true;  // Успешная коррекция
}

// ============================================================================
// ЧАСТЬ 3: DO DECODE - Основное декодирование
// ============================================================================

/**
* Внутренняя функция декодирования (без обработки зеркального отражения).
* Параметры:
*   - bits: битовая матрица нормализованного кода
* Возвращает: DecoderResult с результатами
*/
static DecoderResult DoDecode(const BitMatrix& bits)
{
    // Получение версии DataMatrix по размерам матрицы
    // Version содержит информацию о размерах, ECC и т.д.
    const Version* version = VersionForDimensionsOf(bits);
    if (version == nullptr)
        return FormatError("Invalid matrix dimension");  // Неверный размер

    // Извлечение кодовых слов из битовой матрицы
    // CodewordsFromBitMatrix следует алгоритму из ISO 16022 (Utah pattern)
    ByteArray codewords = CodewordsFromBitMatrix(bits, *version);
    if (codewords.empty())
        return FormatError("Invalid number of code words");  // Ошибка извлечения

    // Специальная обработка для версии 144x144 (issue #259)
    bool fix259 = false;

retry:  // Метка для повторной попытки с fix259
    // Разделение кодовых слов на блоки данных
    // Каждый блок имеет data codewords и error correction codewords
    std::vector<DataBlock> dataBlocks = GetDataBlocks(codewords, *version, fix259);
    if (dataBlocks.empty())
        return FormatError("Invalid number of data blocks");

    // Подсчёт общего количества data байтов
    // Суммируем numDataCodewords всех блоков
    ByteArray resultBytes(TransformReduce(dataBlocks, 0,
        [](const auto& db) { return db.numDataCodewords; }));

    // Количество блоков данных
    const int dataBlocksCount = Size(dataBlocks);
    
    // Обработка каждого блока
    for (int j = 0; j < dataBlocksCount; j++) {
        // Извлечение ссылки на блок
        auto& [numDataCodewords, codewords] = dataBlocks[j];
        
        // Коррекция ошибок Reed-Solomon для блока
        if (!CorrectErrors(codewords, numDataCodewords)) {
            // Специальная обработка для 144x144 (перераспределение EC блоков)
            if (version->versionNumber == 24 && !fix259) {
                fix259 = true;
                goto retry;  // Повтор с fix259
            }
            return ChecksumError();  // Ошибка контрольной суммы
        }

        // Де-интерливинг: копирование data байтов в результат
        // Байты из разных блоков чередуются
        for (int i = 0; i < numDataCodewords; i++) {
            resultBytes[i * dataBlocksCount + j] = codewords[i];
        }
    }

    // Отладочная печать (если определена PRINT_DEBUG)
#ifdef PRINT_DEBUG
    if (fix259)
        printf("-> needed retry with fix259 for 144x144 symbol\n");
#endif

    // Парсинг битового потока в текст
    return DecodedBitStreamParser::Decode(std::move(resultBytes), version->isDMRE())
        .setVersionNumber(version->versionNumber)
        .addExtra(BarcodeExtra::Version,
                  std::to_string(version->symbolHeight) + 'x' +
                  std::to_string(version->symbolWidth));
}

// ============================================================================
// ЧАСТЬ 4: FLIPPED L - Обработка зеркального отражения
// ============================================================================

/**
* Создание зеркального отражения битовой матрицы (L-образный flip).
* Преобразование: (x, y) -> (width-1-y, height-1-x)
* Используется для обработки зеркально отражённых кодов.
*/
static BitMatrix FlippedL(const BitMatrix& bits)
{
    // Создание результирующей матрицы (поменяны ширина и высота)
    BitMatrix res(bits.height(), bits.width());
    
    // Копирование с L-образным отражением
    for (int y = 0; y < res.height(); ++y)
        for (int x = 0; x < res.width(); ++x)
            // Отражение: новый (x,y) = старый (width-1-y, height-1-x)
            res.set(x, y, bits.get(bits.width() - 1 - y, bits.height() - 1 - x));
    
    return res;  // Возврат зеркальной матрицы
}

/**
* Публичная функция декодирования с обработкой зеркального отражения.
* Параметры:
*   - bits: битовая матрица нормализованного кода
* Возвращает: DecoderResult с результатами
*/
DecoderResult Decode(const BitMatrix& bits)
{
    // Попытка декодирования оригинальной матрицы
    auto res = DoDecode(bits);
    
    // Если успешно - возвращаем результат
    if (res.isValid())
        return res;

    // Попытка декодирования зеркального отражения
    // Если ошибка не ChecksumError, пробуем зеркальную версию
    if (auto mirroredRes = DoDecode(FlippedL(bits));
        mirroredRes.error().type() != Error::Checksum) {
        mirroredRes.setIsMirrored(true);  // Установка флага зеркальности
        return mirroredRes;
    }

    // Возврат оригинального результата (с ошибкой)
    return res;
}

} // namespace ZXing::DataMatrix

// ============================================================================
// КРАТКОЕ ОПИСАНИЕ ПРОЦЕССА ДЕКОДИРОВАНИЯ:
//
// 1. DoDecode(bits):
//    a. VersionForDimensionsOf() - определение версии по размерам
//    b. CodewordsFromBitMatrix() - извлечение кодовых слов (Utah pattern)
//    c. GetDataBlocks() - разделение на блоки
//    d. CorrectErrors() - коррекция Reed-Solomon
//    e. DecodedBitStreamParser::Decode() - парсинг в текст
//
// 2. Обработка зеркального отражения (FlippedL)
//
// 3. Режимы кодирования:
//    - ASCII (1-128): прямой текст
//    - C40 (230): заглавные буквы
//    - Text (239): строчные буквы
//    - Base256 (231): двоичные данные
//    - EDIFACT (240): EDI данные
//    - ANSI X12 (238): EDI данные
// ============================================================================
