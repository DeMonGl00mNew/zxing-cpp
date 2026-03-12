// ============================================================================
// Файл: DMDetector.cpp (Аннотированная версия с ключевыми функциями)
// Назначение: Детекция DataMatrix кодов на изображении
// Описание: Содержит три алгоритма детекции:
//           1. DetectOld() - классический алгоритм (fallback)
//           2. DetectNew() - основной алгоритм на основе трассировки рёбер
//           3. DetectPure() - быстрая детекция для чистых изображений
// ============================================================================

/*
* Copyright 2016 Nu-book Inc.
* Copyright 2016 ZXing authors
* Copyright 2017 Axel Waggershauser
*/
// SPDX-License-Identifier: Apache-2.0

#include "DMDetector.h"           // Объявление функции Detect()

// Подключение необходимых заголовочных файлов
#include "BitMatrix.h"            // Битовая матрица (1 бит на пиксель)
#include "BitMatrixCursor.h"      // Курсор для перемещения по битовой матрице
#include "Matrix.h"               // Матрица для различных вычислений
#include "DetectorResult.h"       // Результат детекции (битовая матрица + позиция)
#include "GridSampler.h"          // Сэмплирование сетки (перспективная трансформация)
#include "LogMatrix.h"            // Логирование для отладки
#include "Point.h"                // Точки (PointI, PointF) для координат
#include "RegressionLine.h"       // Регрессионная линия для аппроксимации границ
#include "ResultPoint.h"          // Результат с координатами точки
#include "StdScope.h"             // RAII утилиты
#include "WhiteRectDetector.h"    // Детекция белого прямоугольника

#include <algorithm>              // Алгоритмы STL (sort, min, max, copy)
#include <array>                  // std::array для фиксированных массивов
#include <cassert>                // assert() для отладочных проверок
#include <cmath>                  // Математические функции (abs, round)
#include <cstdlib>                // Стандартные функции C
#include <map>                    // std::map для ассоциативных массивов
#include <utility>                // std::swap, std::move
#include <vector>                 // std::vector для динамических массивов

// Условная компиляция для отладочной печати
// Если PRINT_DEBUG не определён, printf и printv становятся пустыми макросами
#ifndef PRINT_DEBUG
#define printf(...){}              // Пустой макрос для printf (отключена отладка)
#define printv(...){}              // Пустой макрос для printv (отключена отладка)
#else
// Макрос для печати вектора значений
#define printv(fmt, vec) \
for (auto v : vec) \
    printf(fmt, v); \
printf("\n");
#endif

namespace ZXing::DataMatrix {  // Пространство имён ZXing::DataMatrix

// ============================================================================
// ЧАСТЬ 1: СТАРЫЙ АЛГОРИТМ (DetectOld) - FALLBACK
// ============================================================================
/**
* Старый алгоритм на основе оригинального ZXing Java.
* Работает хуже нового, но лучше обрабатывает зашумлённые края.
* Используется только если tryHarder=true и новый алгоритм не сработал.
*/

// Структура для хранения двух точек и количества переходов между ними
// Используется для подсчёта черно-белых переходов вдоль линии
struct ResultPointsAndTransitions
{
    const ResultPoint* from;     // Указатель на начальную точку
    const ResultPoint* to;       // Указатель на конечную точку
    int transitions;             // Количество переходов чёрный/белый
};

/**
* Подсчёт количества черно-белых переходов между двумя точками.
* Использует алгоритм, похожий на алгоритм Брезенхэма.
* Параметры:
*   - image: битовая матрица для анализа
*   - from: начальная точка
*   - to: конечная точка
* Возвращает: ResultPointsAndTransitions с подсчитанными переходами
*/
static ResultPointsAndTransitions TransitionsBetween(const BitMatrix& image,
                                                     const ResultPoint& from,
                                                     const ResultPoint& to)
{
    // Получаем целочисленные координаты начальной и конечной точек
    int fromX = static_cast<int>(from.x());  // Преобразование float -> int
    int fromY = static_cast<int>(from.y());
    int toX = static_cast<int>(to.x());
    int toY = static_cast<int>(to.y());
    
    // Определяем, является ли линия "крутой" (угол > 45 градусов)
    // Если изменение по Y больше, чем по X - линия крутая
    bool steep = std::abs(toY - fromY) > std::abs(toX - fromX);
    
    // Для крутых линий меняем X и Y местами
    // Это упрощает алгоритм, так как всегда идем по X
    if (steep) {
        std::swap(fromX, fromY);  // Меняем координаты местами
        std::swap(toX, toY);
    }

    // Вычисляем абсолютные разности координат
    int dx = std::abs(toX - fromX);  // Разность по X
    int dy = std::abs(toY - fromY);  // Разность по Y
    
    // Переменная ошибки для алгоритма Брезенхэма
    // Инициализируется как -dx/2 для корректной работы
    int error = -dx / 2;
    
    // Направления шагов (1 или -1 в зависимости от направления линии)
    int ystep = fromY < toY ? 1 : -1;  // +1 если движемся вниз, -1 если вверх
    int xstep = fromX < toX ? 1 : -1;  // +1 если движемся вправо, -1 если влево
    
    int transitions = 0;  // Счётчик переходов чёрный/белый
    
    // Определяем цвет начальной точки (чёрный или белый)
    // steep ? fromY : fromX - выбираем правильные координаты для крутых линий
    bool inBlack = image.get(steep ? fromY : fromX, steep ? fromX : fromY);
    
    // Основной цикл алгоритма Брезенхэма
    // Движемся от fromX до toX с шагом xstep
    for (int x = fromX, y = fromY; x != toX; x += xstep) {
        // Получаем цвет текущей точки
        bool isBlack = image.get(steep ? y : x, steep ? x : y);
        
        // Если цвет изменился (чёрный -> белый или белый -> чёрный)
        if (isBlack != inBlack) {
            transitions++;      // Увеличиваем счётчик переходов
            inBlack = isBlack;  // Запоминаем новый цвет
        }
        
        // Обновляем ошибку для алгоритма Брезенхэма
        error += dy;
        
        // Если ошибка превысила порог, делаем шаг по Y
        if (error > 0) {
            if (y == toY) {  // Если достигли конечной Y, прерываем
                break;
            }
            y += ystep;      // Шаг по Y
            error -= dx;     // Корректируем ошибку
        }
    }
    
    // Возвращаем структуру с результатами
    return ResultPointsAndTransitions{ &from, &to, transitions };
}

/**
* Проверка, находится ли точка внутри изображения.
* Параметры:
*   - p: точка для проверки
*   - imgWidth: ширина изображения
*   - imgHeight: высота изображения
* Возвращает: true если точка внутри, false если за пределами
*/
static bool IsValidPoint(const ResultPoint& p, int imgWidth, int imgHeight)
{
    // Проверка всех четырёх условий:
    // p.x() >= 0 - не левее левого края
    // p.x() < imgWidth - не правее правого края
    // p.y() > 0 - не выше верхнего края
    // p.y() < imgHeight - не ниже нижнего края
    return p.x() >= 0 && p.x() < imgWidth && p.y() > 0 && p.y() < imgHeight;
}

/**
* Шаблонная функция округления до ближайшего float.
* Параметры:
*   - x: значение для округления (любой числовой тип)
* Возвращает: округлённое значение как float
*/
template <typename T>
static float RoundToNearestF(T x)
{
    // std::round() округляет до ближайшего целого
    // static_cast<float> преобразует результат в float
    return static_cast<float>(std::round(x));
}

/**
* Коррекция позиции верхнего правого угла для прямоугольной матрицы.
* DataMatrix может быть прямоугольным (например, 8x18, 16x48).
* Эта функция корректирует позицию белого модуля в правом верхнем углу.
*/
static bool CorrectTopRightRectangular(const BitMatrix& image,
                                       const ResultPoint& bottomLeft,
                                       const ResultPoint& bottomRight,
                                       const ResultPoint& topLeft,
                                       const ResultPoint& topRight,
                                       int dimensionTop,     // Количество модулей сверху
                                       int dimensionRight,   // Количество модулей справа
                                       ResultPoint& result)  // Выходной результат
{
    // Вычисляем коррекцию для верхней стороны
    // distance() - евклидово расстояние между точками
    // corr - размер одного модуля в пикселях
    float corr = RoundToNearestF(distance(bottomLeft, bottomRight)) / static_cast<float>(dimensionTop);
    
    // Нормализуем расстояние верхней стороны
    float norm = RoundToNearestF(distance(topLeft, topRight));
    
    // Вычисляем косинус и синус угла наклона верхней стороны
    float cos = (topRight.x() - topLeft.x()) / norm;  // Косинус угла
    float sin = (topRight.y() - topLeft.y()) / norm;  // Синус угла
    
    // Вычисляем первую кандидат-точку (коррекция вдоль верхней стороны)
    ResultPoint c1(topRight.x() + corr*cos, topRight.y() + corr*sin);

    // Повторяем вычисления для правой стороны
    corr = RoundToNearestF(distance(bottomLeft, topLeft)) / (float)dimensionRight;
    norm = RoundToNearestF(distance(bottomRight, topRight));
    cos = (topRight.x() - bottomRight.x()) / norm;
    sin = (topRight.y() - bottomRight.y()) / norm;

    // Вычисляем вторую кандидат-точку (коррекция вдоль правой стороны)
    ResultPoint c2(topRight.x() + corr*cos, topRight.y() + corr*sin);

    // Проверяем, находится ли c1 внутри изображения
    if (!IsValidPoint(c1, image.width(), image.height())) {
        // Если c1 вне изображения, пробуем c2
        if (IsValidPoint(c2, image.width(), image.height())) {
            result = c2;  // c2 подходит
            return true;
        }
        return false;  // Обе точки не подходят
    }
    
    // Проверяем c2
    if (!IsValidPoint(c2, image.width(), image.height())) {
        result = c1;  // c1 подходит
        return true;
    }

    // Если обе точки внутри изображения, выбираем лучшую
    // Считаем переходы для каждой кандидат-точки
    int l1 = std::abs(dimensionTop - TransitionsBetween(image, topLeft, c1).transitions) +
             std::abs(dimensionRight - TransitionsBetween(image, bottomRight, c1).transitions);
    int l2 = std::abs(dimensionTop - TransitionsBetween(image, topLeft, c2).transitions) +
             std::abs(dimensionRight - TransitionsBetween(image, bottomRight, c2).transitions);

    // Выбираем точку с минимальным отклонением от ожидаемого количества переходов
    result = l1 <= l2 ? c1 : c2;
    return true;
}

/**
* Коррекция позиции верхнего правого угла для квадратной матрицы.
* Аналогична CorrectTopRightRectangular, но для квадратного случая.
*/
static ResultPoint CorrectTopRight(const BitMatrix& image,
                                   const ResultPoint& bottomLeft,
                                   const ResultPoint& bottomRight,
                                   const ResultPoint& topLeft,
                                   const ResultPoint& topRight,
                                   int dimension)  // Размер стороны квадрата
{
    // Вычисление первой кандидат-точки (аналогично rectangular версии)
    float corr = RoundToNearestF(distance(bottomLeft, bottomRight)) / (float)dimension;
    float norm = RoundToNearestF(distance(topLeft, topRight));
    float cos = (topRight.x() - topLeft.x()) / norm;
    float sin = (topRight.y() - topLeft.y()) / norm;
    ResultPoint c1(topRight.x() + corr * cos, topRight.y() + corr * sin);

    // Вычисление второй кандидат-точки
    corr = RoundToNearestF(distance(bottomLeft, topLeft)) / (float)dimension;
    norm = RoundToNearestF(distance(bottomRight, topRight));
    cos = (topRight.x() - bottomRight.x()) / norm;
    sin = (topRight.y() - bottomRight.y()) / norm;
    ResultPoint c2(topRight.x() + corr * cos, topRight.y() + corr * sin);

    // Проверка валидности кандидат-точек
    if (!IsValidPoint(c1, image.width(), image.height())) {
        if (!IsValidPoint(c2, image.width(), image.height()))
            return topRight;  // Обе невалидны, возвращаем исходную
        return c2;  // Возвращаем c2
    }
    if (!IsValidPoint(c2, image.width(), image.height()))
        return c1;  // Возвращаем c1

    // Выбор лучшей точки по количеству переходов
    int l1 = std::abs(TransitionsBetween(image, topLeft, c1).transitions -
                      TransitionsBetween(image, bottomRight, c1).transitions);
    int l2 = std::abs(TransitionsBetween(image, topLeft, c2).transitions -
                      TransitionsBetween(image, bottomRight, c2).transitions);
    return l1 <= l2 ? c1 : c2;  // Возвращаем лучшую точку
}

/**
* Сэмплирование сетки - преобразование искажённой матрицы в прямоугольную.
* Использует перспективную трансформацию для выравнивания кода.
*/
static DetectorResult SampleGrid(const BitMatrix& image,
                                 const ResultPoint& topLeft,
                                 const ResultPoint& bottomLeft,
                                 const ResultPoint& bottomRight,
                                 const ResultPoint& topRight,
                                 int width,   // Ширина в модулях
                                 int height)  // Высота в модулях
{
    // Вызов функции SampleGrid из GridSampler.h
    // Создаёт перспективную трансформацию из 4 углов
    // Возвращает нормализованную битовую матрицу размера width x height
    return SampleGrid(image, width, height,
                      {Rectangle(width, height, 0), {topLeft, topRight, bottomRight, bottomLeft}});
}

/**
* Вычисление Z-компоненты векторного произведения векторов BC и BA.
* Используется для определения ориентации трёх точек (по/против часовой стрелки).
*/
static float CrossProductZ(const ResultPoint& a,
                           const ResultPoint& b,
                           const ResultPoint& c)
{
    // Векторное произведение: (C-B) × (A-B)
    // Положительное значение = точки против часовой стрелки
    // Отрицательное значение = точки по часовой стрелке
    return (c.x() - b.x())*(a.y() - b.y()) - (c.y() - b.y())*(a.x() - b.x());
}

/**
* Упорядочивание трёх точек в порядке [A,B,C], где:
* - B - точка, ближайшая к двум другим (угол L-образного паттерна)
* - AB < AC и BC < AC
* - Угол между BC и BA < 180 градусов
*/
static void OrderByBestPatterns(const ResultPoint*& p0,
                                const ResultPoint*& p1,
                                const ResultPoint*& p2)
{
    // Вычисление расстояний между всеми парами точек
    auto zeroOneDistance = distance(*p0, *p1);  // Расстояние между p0 и p1
    auto oneTwoDistance = distance(*p1, *p2);   // Расстояние между p1 и p2
    auto zeroTwoDistance = distance(*p0, *p2);  // Расстояние между p0 и p2

    // Объявление указателей на переупорядоченные точки
    const ResultPoint* pointA;
    const ResultPoint* pointB;
    const ResultPoint* pointC;
    
    // Определение, какая точка является B (ближайшая к двум другим)
    // B - это точка, от которой два расстояния наименьшие
    if (oneTwoDistance >= zeroOneDistance && oneTwoDistance >= zeroTwoDistance) {
        pointB = p0;  // p0 - самая дальняя от двух других, значит p0 = B
        pointA = p1;  // p1 и p2 - кандидаты на A и C
        pointC = p2;
    }
    else if (zeroTwoDistance >= oneTwoDistance && zeroTwoDistance >= zeroOneDistance) {
        pointB = p1;  // p1 - B
        pointA = p0;
        pointC = p2;
    }
    else {
        pointB = p2;  // p2 - B
        pointA = p0;
        pointC = p1;
    }

    // Использование векторного произведения для определения правильности порядка A и C
    // Если BC × BA < 0, точки идут по часовой стрелке, нужно поменять A и C
    if (CrossProductZ(*pointA, *pointB, *pointC) < 0.0f) {
        std::swap(pointA, pointC);  // Меняем A и C местами
    }

    // Запись упорядоченных точек обратно во входные параметры
    p0 = pointA;  // A - первый угол
    p1 = pointB;  // B - угол L-паттерна
    p2 = pointC;  // C - третий угол
}

/**
* Старый алгоритм детекции (DetectOld).
* Использует DetectWhiteRect для поиска белого прямоугольника,
* затем обрезает углы до нахождения чёрных пикселей.
*/
static DetectorResult DetectOld(const BitMatrix& image)
{
    // Объявление четырёх угловых точек
    ResultPoint pointA, pointB, pointC, pointD;
    
    // Попытка обнаружить белый прямоугольник (ограничивающую область кода)
    // Если не удалось, возвращаем пустой результат
    if (!DetectWhiteRect(image, pointA, pointB, pointC, pointD))
        return {};

    // Точки A и D находятся на диагонали друг от друга
    // Точки B и C также на диагонали
    // Нужно определить, какие стороны являются сплошными чёрными линиями (L-паттерн)
    // Для этого считаем переходы между всеми четырьмя точками
    std::array transitions = {
        TransitionsBetween(image, pointA, pointB),  // Переходы A-B
        TransitionsBetween(image, pointA, pointC),  // Переходы A-C
        TransitionsBetween(image, pointB, pointD),  // Переходы B-D
        TransitionsBetween(image, pointC, pointD),  // Переходы C-D
    };
    
    // Сортировка переходов по возрастанию
    // Первые два будут сплошными чёрными сторонами (наименьшее количество переходов)
    // Последние два - чередующимися чёрно-белыми сторонами
    std::sort(transitions.begin(), transitions.end(),
              [](const auto& a, const auto& b) { return a.transitions < b.transitions; });

    // Извлечение отсортированных переходов
    const auto& lSideOne = transitions[0];   // Первая L-сторона (меньше всего переходов)
    const auto& lSideTwo = transitions[1];   // Вторая L-сторона
    
    // Проверка: L-стороны должны иметь не более 2 переходов (возможные искажения)
    // Если переходов больше 2, это не похоже на DataMatrix
    if (lSideTwo.transitions > 2)
        return {};

    // Определение точки пересечения L-сторон (нижний левый угол)
    // Подсчитываем, сколько раз каждая точка встречается в концах сторон
    std::map<const ResultPoint*, int> pointCount;
    pointCount[lSideOne.from] += 1;  // Увеличиваем счётчик для начальной точки
    pointCount[lSideOne.to] += 1;    // Увеличиваем счётчик для конечной точки
    pointCount[lSideTwo.from] += 1;
    pointCount[lSideTwo.to] += 1;

    // Объявление переменных для углов
    const ResultPoint* bottomRight = nullptr;
    const ResultPoint* bottomLeft = nullptr;
    const ResultPoint* topLeft = nullptr;
    
    // Анализ счётчиков точек
    // Точка, встречающаяся 2 раза - это пересечение L-сторон (bottomLeft)
    for (const auto& [point, count] : pointCount) {
        if (count == 2) {
            bottomLeft = point;  // Точка с count=2 - это нижний левый угол
        }
        else {
            // Остальные точки - это topLeft и bottomRight
            // Присваиваем их произвольно, потом отсортируем
            if (bottomRight == nullptr) {
                bottomRight = point;
            }
            else {
                topLeft = point;
            }
        }
    }

    // Проверка: все три угла должны быть найдены
    if (bottomRight == nullptr || bottomLeft == nullptr || topLeft == nullptr)
        return {};

    // Сортировка точек для правильного определения topLeft и bottomRight
    OrderByBestPatterns(bottomRight, bottomLeft, topLeft);

    // Определение верхнего правого угла
    // Это точка, которую мы не нашли в L-сторонах
    const ResultPoint* topRight;
    if (pointCount.find(&pointA) == pointCount.end()) {
        topRight = &pointA;
    }
    else if (pointCount.find(&pointB) == pointCount.end()) {
        topRight = &pointB;
    }
    else if (pointCount.find(&pointC) == pointCount.end()) {
        topRight = &pointC;
    }
    else {
        topRight = &pointD;
    }

    // Определение размеров матрицы путём подсчёта переходов
    // Начинаем внутри чёрного модуля, поэтому ожидаем на 1 переход меньше размера кода
    // И ещё на 1 меньше, так как заканчиваем на чёрном модуле
    int dimensionTop = TransitionsBetween(image, *topLeft, *topRight).transitions;
    int dimensionRight = TransitionsBetween(image, *bottomRight, *topRight).transitions;

    // Округление до чётного числа (размер DataMatrix всегда чётный)
    if ((dimensionTop & 0x01) == 1) {  // Проверка на нечётность
        dimensionTop++;  // Округление вверх
    }
    dimensionTop += 2;  // Добавляем 2 (учёт начального и конечного модулей)

    if ((dimensionRight & 0x01) == 1) {
        dimensionRight++;
    }
    dimensionRight += 2;

    // Проверка допустимых размеров DataMatrix
    // Минимум: 10x10, Максимум: 144x144 (для квадратных)
    // Для прямоугольных: минимум 8 по одной стороне
    if (dimensionTop < 10 || dimensionTop > 144 || dimensionRight < 8 || dimensionRight > 144 )
        return {};

    ResultPoint correctedTopRight;  // Переменная для скорректированного угла

    // Проверка на прямоугольную форму
    // Если одна сторона более чем в 7/4 раза больше другой - это прямоугольник
    // Допустимые прямоугольные размеры: 8x18, 10x24, 16x48 и т.д.
    if (4 * dimensionTop >= 7 * dimensionRight || 4 * dimensionRight >= 7 * dimensionTop) {
        // Прямоугольная матрица
        
        // Коррекция верхнего правого угла для прямоугольного случая
        if (!CorrectTopRightRectangular(image, *bottomLeft, *bottomRight, *topLeft, *topRight,
                                        dimensionTop, dimensionRight, correctedTopRight)) {
            correctedTopRight = *topRight;  // Если коррекция не удалась, используем исходную
        }

        // Пересчёт размеров с использованием скорректированного угла
        dimensionTop = TransitionsBetween(image, *topLeft, correctedTopRight).transitions;
        dimensionRight = TransitionsBetween(image, *bottomRight, correctedTopRight).transitions;

        // Повторное округление до чётного
        if ((dimensionTop & 0x01) == 1) {
            dimensionTop++;
        }
        if ((dimensionRight & 0x01) == 1) {
            dimensionRight++;
        }
    }
    else {
        // Квадратная матрица
        
        int dimension = std::min(dimensionRight, dimensionTop);  // Минимальный размер
        
        // Коррекция верхнего правого угла для квадратного случая
        correctedTopRight = CorrectTopRight(image, *bottomLeft, *bottomRight, *topLeft, *topRight, dimension);

        // Пересчёт размера с использованием скорректированного угла
        int dimensionCorrected = std::max(TransitionsBetween(image, *topLeft, correctedTopRight).transitions,
                                          TransitionsBetween(image, *bottomRight, correctedTopRight).transitions);
        dimensionCorrected++;  // Добавляем 1
        if ((dimensionCorrected & 0x01) == 1) {  // Округление до чётного
            dimensionCorrected++;
        }

        dimensionTop = dimensionRight = dimensionCorrected;  // Обе стороны равны
    }

    // Сэмплирование сетки - получение нормализованной битовой матрицы
    return SampleGrid(image, *topLeft, *bottomLeft, *bottomRight, correctedTopRight,
                      dimensionTop, dimensionRight);
}

// ============================================================================
// ЧАСТЬ 2: НОВЫЙ АЛГОРИТМ (DetectNew) - ОСНОВНОЙ
// ============================================================================
/**
* Новый алгоритм на основе трассировки рёбер.
* Работает быстрее и точнее старого, особенно на низком разрешении.
*/

// Класс регрессионной линии для DataMatrix
// Наследуется от базового класса RegressionLine
// Добавляет методы для вычисления количества модулей и обработки L-формы
class DMRegressionLine : public RegressionLine
{
    // Вспомогательная функция для вычисления среднего значения
    // Принимает контейнер и фильтр (предикат)
    template <typename Container, typename Filter>
    static double average(const Container& c, Filter f)
    {
        double sum = 0;   // Сумма значений
        int num = 0;      // Количество элементов
        for (const auto& v : c)  // Перебор всех элементов контейнера
            if (f(v)) {          // Применение фильтра
                sum += v;        // Добавление к сумме
                ++num;           // Увеличение счётчика
            }
        return sum / num;  // Возврат среднего значения
    }

public:
    // Разворот точек линии в обратном порядке
    void reverse() { std::reverse(_points.begin(), _points.end()); }

    /**
    * Вычисление количества модулей вдоль линии.
    * Параметры:
    *   - beg: начало линии
    *   - end: конец линии
    * Возвращает: количество модулей (размер в модулях DataMatrix)
    */
    double modules(PointF beg, PointF end)
    {
        // Проверка: должно быть более 3 точек для корректной работы
        assert(_points.size() > 3);

        // Повторное вычисление и фильтрация точек, слишком далёких от линии
        // evaluate(1.5) удаляет выбросы с расстоянием > 1.5 пикселей
        evaluate(1.2, true);

        // Векторы для хранения размеров промежутков и модулей
        std::vector<double> gapSizes, modSizes;
        gapSizes.reserve(_points.size());  // Резервирование памяти

        // Вычисление расстояний между соседними точками, спроецированными на линию
        for (size_t i = 1; i < _points.size(); ++i)
            gapSizes.push_back(distance(project(_points[i]), project(_points[i - 1])));

        // Вычисление ожидаемого расстояния между соседними пикселями
        // bresenhamDirection() возвращает направление линии
        // length() вычисляет длину вектора направления
        auto unitPixelDist = ZXing::length(bresenhamDirection(_points.back() - _points.front()));

        // Вычисление ширины 2 модулей (от первого чёрного пикселя до первого чёрного пикселя)
        double sumFront = distance(beg, project(_points.front())) - unitPixelDist;
        double sumBack = 0;  // (от последнего чёрного пикселя до последнего чёрного пикселя)
        
        // Перебор всех промежутков и классификация их как модули или промежутки
        for (auto dist : gapSizes) {
            // Если промежуток больше 1.9 пикселей - это граница между модулями
            if (dist > 1.9 * unitPixelDist)
                modSizes.push_back(std::exchange(sumBack, 0.0));  // Сохранение накопленной суммы
            sumFront += dist;   // Добавление к передней сумме
            sumBack += dist;    // Добавление к задней сумме
            if (dist > 1.9 * unitPixelDist)
                modSizes.push_back(std::exchange(sumFront, 0.0));
        }
        
        // Проверка на пустой массив (некорректный случай)
        if (modSizes.empty())
            return 0;
        
        // Добавление последней суммы
        modSizes.push_back(sumFront + distance(end, project(_points.back())));
        modSizes.front() = 0;  // Первый элемент невалиден (это sumBack), обнуляем
        
        // Вычисление длины линии без учёта крайних пикселей
        auto lineLength = distance(beg, end) - unitPixelDist;
        
        // Поиск минимального и максимального размера модуля
        auto [iMin, iMax] = std::minmax_element(modSizes.begin() + 1, modSizes.end());
        
        // Вычисление среднего размера модуля (игнорируя нулевые значения)
        auto meanModSize = average(modSizes, [](double dist){ return dist > 0; });

        // Отладочная печать (работает только если определён PRINT_DEBUG)
        printf("unit pixel dist: %.1f\n", unitPixelDist);
        printf("lineLength: %.1f, meanModSize: %.1f (min: %.1f, max: %.1f), gaps: %lu\n",
               lineLength, meanModSize, *iMin, *iMax, modSizes.size());
        printv("%.1f ", modSizes);

        // Фильтрация выбросов: если максимальный размер более чем в 2 раза больше минимального
        if (*iMax > 2 * *iMin) {
            // Проход по всем модулям и объединение соседних маленьких модулей
            for (int i = 1; i < Size(modSizes) - 2; ++i) {
                // Если модуль маленький и сумма с модулем через один маленькая - объединяем
                if (modSizes[i] > 0 && modSizes[i] + modSizes[i + 2] < meanModSize * 1.4)
                    modSizes[i] += std::exchange(modSizes[i + 2], 0);  // Объединение
                else if (modSizes[i] > meanModSize * 1.6)  // Если модуль слишком большой
                    modSizes[i] = 0;  // Обнуляем (выброс)
            }
            printv("%.1f ", modSizes);  // Печать после фильтрации

            // Повторное вычисление среднего после фильтрации
            meanModSize = average(modSizes, [](double dist) { return dist > 0; });
        }
        printf("post filter meanModSize: %.1f\n", meanModSize);

        // Возврат количества модулей: длина линии / средний размер модуля
        return lineLength / meanModSize;
    }

    /**
    * Обрезка линии, если она имеет L-образную форму.
    * L-форма означает, что линия проходит через угол DataMatrix.
    * Возвращает: true если линия была обрезана, false если нет
    */
    bool truncateIfLShape()
    {
        auto lenThis = Size(_points);  // Количество точек в линии
        
        // Построение прямой линии от начала до конца
        auto lineAB = RegressionLine(_points.front(), _points.back());
        
        // Проверка: если точек меньше 16 или отклонение от прямой меньше 5 - это не L-форма
        if (lenThis < 16 || lineAB.distance(_points[lenThis / 2]) < 5)
            return false;

        // Поиск точки с максимальным отклонением от прямой
        auto maxP = _points.begin();  // Итератор на точку с максимумом
        double maxD = 0.0;            // Максимальное отклонение
        for (auto p = _points.begin(); p != _points.end(); ++p) {
            auto d = lineAB.distance(*p);  // Вычисление отклонения
            if (d > maxD) {
                maxP = p;   // Запоминание новой точки максимума
                maxD = d;   // Запоминание нового значения максимума
            }
        }

        // Вычисление длин двух "ног" L-формы
        auto lenL = distance(_points.front(), *maxP) - 1;  // Длина первой ноги
        auto lenB = distance(*maxP, _points.back()) - 1;   // Длина второй ноги
        
        // Проверка: максимальное отклонение должно быть больше половины меньшей ноги
        if (maxD < std::min(lenL, lenB) / 2)
            return false;

        // Установка направления внутрь (для продолжения трассировки)
        setDirectionInward(_points.back() - *maxP);

        // Обрезка точек до точки изгиба (минус 1 для запаса)
        _points.resize(std::distance(_points.begin(), maxP) - 1);

        return true;  // Успешная обрезка
    }
};

// ============================================================================
// КЛАСС EdgeTracer - Трассировщик рёбер
// ============================================================================
/**
* Класс для трассировки вдоль границ чёрно-белых переходов.
* Наследуется от BitMatrixCursorF (курсор с плавающей точкой).
* Основной рабочий инструмент нового алгоритма детекции.
*/
class EdgeTracer : public BitMatrixCursorF
{
    // Перечисление результатов шага трассировки
    enum class StepResult { FOUND, OPEN_END, CLOSED_END };

    /**
    * Выполнение одного шага трассировки вдоль края.
    * Параметры:
    *   - dEdge: направление вдоль края (перпендикулярно направлению движения)
    *   - maxStepSize: максимальный размер шага
    *   - goodDirection: флаг, указывает на хорошее направление (линия валидна)
    * Возвращает: StepResult - результат шага
    */
    // Принудительная inline-оптимизация для максимальной производительности
    // Это даёт до 10% ускорения при трассировке
#if defined(__clang__) || defined(__GNUC__)
    inline __attribute__((always_inline))
#elif defined(_MSC_VER)
    __forceinline
#endif
    StepResult traceStep(PointF dEdge, int maxStepSize, bool goodDirection)
    {
        // Нормализация направления края (округление до ближайшего основного направления)
        dEdge = mainDirection(dEdge);
        
        // Перебор возможных смещений вдоль края (breadth) и шагов вперёд (step)
        for (int breadth = 1; breadth <= (maxStepSize == 1 ? 2 : (goodDirection ? 1 : 3)); ++breadth)
            for (int step = 1; step <= maxStepSize; ++step)
                for (int i = 0; i <= 2*(step/4+1) * breadth; ++i) {
                    // Вычисление позиции края с учётом шага и смещения
                    auto pEdge = p + step * d + (i&1 ? (i+1)/2 : -i/2) * dEdge;
                    log(pEdge);  // Логирование позиции (для отладки)

                    // Проверка: если пиксель не чёрный, продолжаем поиск
                    if (!blackAt(pEdge + dEdge))
                        continue;

                    // Найден чёрный пиксель - идём "наружу" пока не достигнем границы ч/б
                    for (int j = 0; j < std::max(maxStepSize, 3) && isIn(pEdge); ++j) {
                        // Если достигли белого пикселя - нашли границу
                        if (whiteAt(pEdge)) {
                            // Проверка на отсутствие прогресса (защита от зацикливания)
                            assert(p != centered(pEdge));
                            
                            // Обновление текущей позиции (округление до центра пикселя)
                            p = centered(pEdge);

                            // Проверка истории посещений (защита от повторного прохождения)
                            if (history && maxStepSize == 1) {
                                if (history->get(PointI(p)) == state)
                                    return StepResult::CLOSED_END;  // Уже посещали
                                history->set(PointI(p), state);  // Отмечаем как посещённое
                            }

                            return StepResult::FOUND;  // Успешный шаг
                        }
                        // Движение наружу от края
                        pEdge = pEdge - dEdge;
                        // Дополнительная коррекция если встретился чёрный пиксель сзади
                        if (blackAt(pEdge - d))
                            pEdge = pEdge - d;
                        log(pEdge);  // Логирование
                    }
                    // Не найдена валидная граница в разумном диапазоне
                    return StepResult::CLOSED_END;
                }
        return StepResult::OPEN_END;  // Конец линии не найден (открытый конец)
    }

public:
    // Матрица истории посещений (для tryHarder режима)
    // Тип StateMatrix = Matrix<int8_t>
    StateMatrix* history = nullptr;
    
    // Текущее состояние (номер прохода) для маркировки посещённых точек
    int state = 0;

    // Наследование конструкторов базового класса
    using BitMatrixCursorF::BitMatrixCursor;

    /**
    * Обновление направления от исходной точки.
    * Используется для коррекции направления при трассировке.
    */
    bool updateDirectionFromOrigin(PointF origin)
    {
        auto old_d = d;  // Сохранение старого направления
        setDirection(p - origin);  // Установка нового направления от origin к текущей точке
        
        // Проверка: если новое направление направлено "назад" (угол > 90°)
        // dot() < 0 означает угол больше 90 градусов
        if (dot(d, old_d) < 0)
            return false;  // Прерывание - движемся в неправильном направлении
        
        // Коррекция направления для предотвращения бесконечных циклов
        // Если направление точно на границе квадрантов (45°, 135° и т.д.)
        if (std::abs(d.x) == std::abs(d.y))
            d = mainDirection(old_d) + 0.99f * (d - mainDirection(old_d));
        else if (mainDirection(d) != mainDirection(old_d))
            // Если направление перешло в другой квадрант
            d = mainDirection(old_d) + 0.99f * mainDirection(d);
        return true;
    }

    /**
    * Обновление направления от регрессионной линии.
    * Более точная версия, использует все точки линии.
    */
    bool updateDirectionFromLine(RegressionLine& line)
    {
        // evaluate(1.5) проверяет валидность линии с порогом 1.5 пикселя
        return line.evaluate(1.5) && updateDirectionFromOrigin(p - line.project(p) + line.points().front());
    }

    /**
    * Обновление направления от центроида линии.
    * Более быстрая, но менее точная версия.
    */
    bool updateDirectionFromLineCentroid(RegressionLine& line)
    {
        // centroid() возвращает среднюю точку всех точек линии
        return updateDirectionFromOrigin(line.centroid());
    }

    /**
    * Трассировка линии с добавлением точек в регрессионную линию.
    * Параметры:
    *   - dEdge: направление вдоль края
    *   - line: регрессионная линия для накопления точек
    * Возвращает: true если трассировка успешна, false если прервана
    */
    bool traceLine(PointF dEdge, RegressionLine& line)
    {
        // Установка направления линии внутрь (к центру кода)
        line.setDirectionInward(dEdge);
        
        // Бесконечный цикл трассировки (прерывается внутри)
        do {
            log(p);  // Логирование текущей точки
            line.add(p);  // Добавление точки в регрессионную линию
            
            // Каждые 50 точек проверяем и корректируем направление
            if (line.points().size() % 50 == 10 && !updateDirectionFromLineCentroid(line))
                return false;  // Коррекция не удалась
            
            // Выполнение шага трассировки
            auto stepResult = traceStep(dEdge, 1, line.isValid());
            
            // Если шаг не удался (OPEN_END или CLOSED_END)
            if (stepResult != StepResult::FOUND)
                // Успех только если открытый конец и линия валидна
                return stepResult == StepResult::OPEN_END && line.points().size() > 1 &&
                       updateDirectionFromLineCentroid(line);
        } while (true);  // Продолжение до прерывания
    }

    /**
    * Трассировка промежутков (gaps) между модулями.
    * Используется для подсчёта модулей вдоль верхней и правой сторон.
    * Параметры:
    *   - dEdge: направление вдоль края
    *   - line: регрессионная линия для накопления точек
    *   - maxStepSize: максимальный размер шага
    *   - finishLine: линия завершения (для остановки)
    *   - minDist: минимальное расстояние (для ранней остановки)
    * Возвращает: true если успешно, false если прервано
    */
    bool traceGaps(PointF dEdge, RegressionLine& line, int maxStepSize,
                   const RegressionLine& finishLine = {}, double minDist = 0)
    {
        // Установка направления линии внутрь
        line.setDirectionInward(dEdge);
        
        int gaps = 0, steps = 0, maxStepsPerGap = maxStepSize;  // Счётчики
        PointF lastP;  // Последняя позиция (для детекции зацикливания)
        
        do {
            // Детекция зацикливания (отсутствие прогресса)
            // Это исправляет зависания на ложных срабатываниях
            if (p == std::exchange(lastP, p) || steps++ > (gaps == 0 ? 2 : gaps + 1) * maxStepsPerGap)
                return false;  // Зацикливание обнаружено
            
            log(p);  // Логирование позиции

            // Проверка: если слишком далеко от кода (дрейф наружу)
            if (line.isValid() && line.signedDistance(p) < -5 &&
                (!line.evaluate() || line.signedDistance(p) < -5))
                return false;  // Прерывание - слишком далеко

            // Проверка: если дрейфуем внутрь кода, возвращаемся на линию
            if (line.isValid() && line.signedDistance(p) > 3) {
                // Проверка угла между направлением и линией
                // Если угол > 45°, линия почти перпендикулярна - прерывание
                if (std::abs(dot(normalized(d), line.normal())) > 0.7)
                    return false;

                // Повторное вычисление линии перед проекцией
                if (!line.evaluate(1.5))
                    return false;

                // Проекция текущей точки на линию
                auto np = line.project(p);
                
                // Обеспечение прогресса при обратном проецировании
                // Защита от зацикливания (см. issue #245)
                while (distance(np, line.project(line.points().back())) < 1)
                    np = np + d;  // Сдвиг вперёд по направлению
                
                p = centered(np);  // Округление до центра пикселя
            }
            else {
                // Вычисление текущего шага от последней точки линии
                auto curStep = line.points().empty() ? PointF() : p - line.points().back();
                // Длина шага в основном направлении
                auto stepLengthInMainDir = line.points().empty() ? 0.0 : dot(mainDirection(d), curStep);
                line.add(p);  // Добавление точки в линию

                // Проверка на большой шаг (пропуск модуля)
                if (stepLengthInMainDir > 1 || maxAbsComponent(curStep) >= 2) {
                    ++gaps;  // Увеличение счётчика промежутков
                    
                    // После 4+ промежутков можно корректировать направление
                    if (gaps >= 4 || line.points().size() > 5) {
                        if (!updateDirectionFromLine(line))
                            return false;  // Коррекция не удалась
                        
                        // Проверка завершения первой половины верхней линии
                        if (minDist && gaps >= 4 && distance(p, line.points().front()) > minDist) {
                            line.pop_back();  // Отмена последнего добавления
                            --gaps;  // Отмена последнего промежутка
                            return true;  // Ранняя остановка
                        }
                    }
                } else if (gaps == 0 && Size(line.points()) >= 2 * maxStepSize) {
                    // Если нет промежутков после достаточного количества точек - это не линия
                    return false;
                }
            }

            // Обновление максимального размера шага на основе finishLine
            if (finishLine.isValid())
                UpdateMin(maxStepSize, static_cast<int>(finishLine.signedDistance(p)));

            // Выполнение шага трассировки
            auto stepResult = traceStep(dEdge, maxStepSize, line.isValid());

            // Проверка результата шага
            if (stepResult != StepResult::FOUND)
                // Успех только если открытый конец и валидная finishLine
                return stepResult == StepResult::OPEN_END && finishLine.isValid() &&
                       static_cast<int>(finishLine.signedDistance(p)) <= maxStepSize + 1;
        } while (true);  // Продолжение до прерывания
    }

    /**
    * Трассировка угла (поворот на 90°).
    * Параметры:
    *   - dir: направление поворота
    *   - corner: выходной параметр - координаты угла
    * Возвращает: true если угол найден, false если нет
    */
    bool traceCorner(PointF dir, PointF& corner)
    {
        step();  // Шаг вперёд
        log(p);  // Логирование
        corner = p;  // Запоминание позиции угла
        std::swap(d, dir);  // Смена направления на перпендикулярное
        traceStep(-1 * dir, 2, false);  // Шаг вдоль нового направления
        printf("turn: %.0f x %.0f -> %.2f, %.2f\n", p.x, p.y, d.x, d.y);  // Отладка

        return isIn(corner) && isIn(p);  // Проверка валидности позиций
    }

    /**
    * Перемещение к следующей белой точке после чёрной.
    * Используется для начального поиска L-паттерна.
    * Возвращает: true если перемещение успешно, false если нет
    */
    bool moveToNextWhiteAfterBlack()
    {
        // Проверка: направление должно быть основным (горизонталь или вертикаль)
        assert(std::abs(d.x + d.y) == 1);

        // Создание счётчика переходов EdgeToEdge
        FastEdgeToEdgeCounter e2e(BitMatrixCursorI(*img, PointI(p), PointI(d)));
        
        // Шаг до следующего края (границы чёрно-белой области)
        int steps = e2e.stepToNextEdge(INT_MAX);
        if (!steps)
            return false;  // Край не найден
        step(steps);  // Перемещение на найденное расстояние
        
        // Если на белой позиции - успех
        if(isWhite())
            return true;

        // Если всё ещё на чёрном, ищем следующий переход
        steps = e2e.stepToNextEdge(INT_MAX);
        if (!steps)
            return false;
        return step(steps);  // Перемещение на границу белого
    }
};

// ============================================================================
// ФУНКЦИЯ Scan() - СКАНИРОВАНИЕ L-ПАТТЕРНА
// ============================================================================
/**
* Сканирование изображения в поисках L-паттерна DataMatrix.
* Это основная функция нового алгоритма, координирующая работу EdgeTracer.
* Параметры:
*   - startTracer: начальный трассировщик для поиска
*   - lines: массив из 4 регрессионных линий (L, B, T, R)
* Возвращает: DetectorResult если код найден, пустой результат если нет
*/
static DetectorResult Scan(EdgeTracer& startTracer, std::array<DMRegressionLine, 4>& lines)
{
    // Цикл поиска: перемещение к следующей белой точке после чёрной
    while (startTracer.moveToNextWhiteAfterBlack()) {
        log(startTracer.p);  // Логирование стартовой позиции

        // Объявление четырёх углов: topLeft, bottomLeft, bottomRight, topRight
        PointF tl, bl, br, tr;
        
        // Ссылки на 4 линии: Left, Bottom, Right, Top
        auto& [lineL, lineB, lineR, lineT] = lines;

        // Сброс всех линий перед новым сканированием
        for (auto& l : lines)
            l.reset();

        // Создание локального трассировщика от стартовой позиции
        auto t = startTracer;
        PointF up, right;  // Векторы направлений вверх и вправо

        // ====================================================================
        // ЭТАП 1: Трассировка левой ноги L-паттерна (вверх)
        // ====================================================================
        t.turnRight();  // Поворот направо (для движения вдоль левого края)
        t.state = 1;    // Установка состояния (для истории посещений)
        
        // Трассировка линии вдоль левого края вверх
        // t.right() - направление вправо (перпендикулярно движению)
        CHECK(t.traceLine(t.right(), lineL));
        
        // Трассировка верхнего левого угла
        CHECK(t.traceCorner(t.right(), tl));
        
        // Разворот линии для правильного порядка точек
        lineL.reverse();
        
        // Создание трассировщика от позиции tl для последующего использования
        auto tlTracer = t;

        // ====================================================================
        // ЭТАП 2: Трассировка левой ноги L-паттерна (вниз)
        // ====================================================================
        t = startTracer;  // Сброс к начальной позиции
        t.state = 1;      // Состояние 1
        t.setDirection(tlTracer.right());  // Установка направления от tl
        
        // Трассировка линии вдоль левого края вниз
        CHECK(t.traceLine(t.left(), lineL));

        // Проверка на L-образную форму и обрезка лишней части
        if (lineL.truncateIfLShape())
            t.p = lineL.points().back();  // Перемещение к концу обрезанной линии
        
        // Коррекция направления от верхнего угла
        t.updateDirectionFromOrigin(tl);
        up = t.back();  // Запоминание направления вверх
        
        // Трассировка нижнего левого угла
        CHECK(t.traceCorner(t.left(), bl));

        // ====================================================================
        // ЭТАП 3: Трассировка нижней ноги L-паттерна (вправо)
        // ====================================================================
        t.state = 2;  // Состояние 2 (новая линия)
        
        // Трассировка линии вдоль нижнего края вправо
        CHECK(t.traceLine(t.left(), lineB));
        
        // Коррекция направления от нижнего левого угла
        t.updateDirectionFromOrigin(bl);
        right = t.front();  // Запоминание направления вправо
        
        // Трассировка нижнего правого угла
        CHECK(t.traceCorner(t.left(), br));

        // ====================================================================
        // ЭТАП 4: Проверка размеров L-паттерна
        // ====================================================================
        // Вычисление длин левой и нижней сторон
        auto lenL = distance(tl, bl) - 1;  // Длина левой стороны
        auto lenB = distance(bl, br) - 1;  // Длина нижней стороны
        
        // Проверка допустимых размеров:
        // - lenL >= 8: минимальная высота 8 модулей
        // - lenB >= 10: минимальная ширина 10 модулей
        // - lenB >= lenL / 4: ширина не менее 1/4 высоты
        // - lenB <= lenL * 18: ширина не более 18x высоты
        CHECK(lenL >= 8 && lenB >= 10 && lenB >= lenL / 4 && lenB <= lenL * 18);

        // Вычисление максимального размера шага для трассировки
        // +1 для запаса, деление на 5 для адаптивности
        auto maxStepSize = static_cast<int>(lenB / 5 + 1);

        // ====================================================================
        // ЭТАП 5: Трассировка верхней стороны (до середины)
        // ====================================================================
        // Установка направления вправо от tl
        tlTracer.setDirection(right);
        
        // Трассировка верхней линии до половины длины
        // minDist = lenB / 2 - минимальное расстояние для ранней остановки
        CHECK(tlTracer.traceGaps(tlTracer.right(), lineT, maxStepSize, {}, lenB / 2));

        // Коррекция maxStepSize на основе длины верхней линии
        maxStepSize = std::min(lineT.length() / 3, static_cast<int>(lenL / 5)) * 2;

        // ====================================================================
        // ЭТАП 6: Трассировка правой стороны (вверх)
        // ====================================================================
        t.setDirection(up);  // Установка направления вверх
        t.state = 3;         // Состояние 3 (новая линия)
        
        // Трассировка правой линии до пересечения с верхней
        CHECK(t.traceGaps(t.left(), lineR, maxStepSize, lineT));
        
        // Трассировка верхнего правого угла
        CHECK(t.traceCorner(t.left(), tr));

        // ====================================================================
        // ЭТАП 7: Проверка размеров всех сторон
        // ====================================================================
        auto lenT = distance(tl, tr) - 1;  // Длина верхней стороны
        auto lenR = distance(tr, br) - 1;  // Длина правой стороны
        
        // Проверка:
        // - |lenT - lenB| / lenB < 0.5: верх и низ примерно равны (допуск 50%)
        // - |lenR - lenL| / lenL < 0.5: лево и право примерно равны
        // - lineT.points().size() >= 5: достаточно точек на верхней линии
        // - lineR.points().size() >= 5: достаточно точек на правой линии
        CHECK(std::abs(lenT - lenB) / lenB < 0.5 && std::abs(lenR - lenL) / lenL < 0.5 &&
              lineT.points().size() >= 5 && lineR.points().size() >= 5);

        // ====================================================================
        // ЭТАП 8: Завершение трассировки верхней линии
        // ====================================================================
        // Продолжение трассировки верхней линии до пересечения с правой
        CHECK(tlTracer.traceGaps(tlTracer.right(), lineT, maxStepSize, lineR));

        // Отладочная печать найденных позиций углов и размеров
        printf("L: %.1f, %.1f ^ %.1f, %.1f > %.1f, %.1f (%d : %d : %d : %d)\n",
               bl.x, bl.y, tl.x - bl.x, tl.y - bl.y, br.x - bl.x, br.y - bl.y,
               (int)lenL, (int)lenB, (int)lenT, (int)lenR);

        // ====================================================================
        // ЭТАП 9: Вычисление регрессионных линий
        // ====================================================================
        // Повторное вычисление всех линий с порогом 1.0 пикселя
        for (auto* l : {&lineL, &lineB, &lineT, &lineR})
            l->evaluate(1.0);

        // ====================================================================
        // ЭТАП 10: Вычисление углов с sub-pixel точностью
        // ====================================================================
        // Пересечение регрессионных линий для получения точных координат углов
        bl = intersect(lineB, lineL);  // Нижний левый = пересечение Bottom и Left
        tl = intersect(lineT, lineL);  // Верхний левый = пересечение Top и Left
        tr = intersect(lineT, lineR);  // Верхний правый = пересечение Top и Right
        br = intersect(lineB, lineR);  // Нижний правый = пересечение Bottom и Right

        // ====================================================================
        // ЭТАП 11: Вычисление размеров в модулях
        // ====================================================================
        int dimT, dimR;           // Размеры по верхней и правой стороне
        double fracT, fracR;      // Дробные части (для проверки квадратности)
        
        // Лямбда-функция для разделения double на целую и дробную части
        auto splitDouble = [](double d, int* i, double* f) {
            *i = std::isnormal(d) ? narrow_cast<int>(std::lround(d)) : 0;
            *f = std::isnormal(d) ? std::abs(d - *i) : INFINITY;
        };
        
        // Вычисление количества модулей вдоль верхней линии
        splitDouble(lineT.modules(tl, tr), &dimT, &fracT);
        // Вычисление количества модулей вдоль правой линии
        splitDouble(lineR.modules(br, tr), &dimR, &fracR);

        // Умножение на 2: dimension = 2x количество переходов
        dimT *= 2;
        dimR *= 2;

        // Отладочная печать позиций углов и размеров
        printf("L: %.1f, %.1f ^ %.1f, %.1f > %.1f, %.1f ^> %.1f, %.1f\n",
               bl.x, bl.y, tl.x - bl.x, tl.y - bl.y, br.x - bl.x, br.y - bl.y, tr.x, tr.y);
        printf("dim: %d x %d\n", dimT, dimR);

        // ====================================================================
        // ЭТАП 12: Обработка почти квадратных матриц
        // ====================================================================
        // Если разница между dimT и dimR меньше 10 - это почти квадрат
        // Используем размер с меньшей дробной частью (более близкий к целому)
        if (std::abs(dimT - dimR) < 10)
            dimT = dimR = fracR < fracT ? dimR : dimT;

        // Проверка допустимых размеров DataMatrix
        // dimT: 10-144 (верхняя сторона), dimR: 8-144 (правая сторона)
        CHECK(dimT >= 10 && dimT <= 144 && dimR >= 8 && dimR <= 144);

        // ====================================================================
        // ЭТАП 13: Коррекция позиций углов (сдвиг к центру на 0.5 модуля)
        // ====================================================================
        // Лямбда-функция для сдвига точки к центру кода
        auto movedTowardsBy = [](PointF a, PointF b1, PointF b2, auto d) {
            // Вычисление биссектрисы угла между векторами (b1-a) и (b2-a)
            // normalized() нормализует вектор (делает длину = 1)
            // Сумма двух нормализованных векторов даёт направление биссектрисы
            return a + d * normalized(normalized(b1 - a) + normalized(b2 - a));
        };

        // ====================================================================
        // ЭТАП 14: Создание квадрилатерала (источник для перспективной трансформации)
        // ====================================================================
        // Сдвиг на 0.5 модуля внутрь: переход от центра белого пикселя к границе кода
        // Это нужно для корректной перспективной трансформации
        QuadrilateralF sourcePoints = {
            // tl (верхний левый) - сдвиг на 0.5 модуля
            movedTowardsBy(tl, tr, bl, 0.5f),
            
            // tr (верхний правый) - сдвиг на 0.3 модуля (меньше для статистики)
            // Зазубренные верхняя и правая линии статистически немного наклонены к центру
            // Поэтому сдвигаем меньше, чтобы не выйти за пределы
            movedTowardsBy(tr, br, tl, 0.3f),
            
            // br (нижний правый) - сдвиг на 0.5 модуля
            movedTowardsBy(br, bl, tr, 0.5f),
            
            // bl (нижний левый) - сдвиг на 0.5 модуля
            movedTowardsBy(bl, tl, br, 0.5f),
        };

        // ====================================================================
        // ЭТАП 15: Сэмплирование сетки (перспективная трансформация)
        // ====================================================================
        // Применение перспективной трансформации для выравнивания кода
        // Rectangle(dimT, dimR, 0) - целевая прямоугольная сетка
        // sourcePoints - исходные искажённые координаты углов
        auto res = SampleGrid(*startTracer.img, dimT, dimR, 
                              PerspectiveTransform(Rectangle(dimT, dimR, 0), sourcePoints));

        // Проверка валидности результата
        CHECK(res.isValid());

        // Возврат успешного результата детекции
        return res;
    }

    // Если какая-либо из CHECK проверок не прошла - возврат пустого результата
    return {};
}

/**
* Новый алгоритм детекции (DetectNew).
* Координирует сканирование изображения в поисках DataMatrix кодов.
* Параметры:
*   - image: битовая матрица (чёрно-белое изображение)
*   - tryHarder: режим расширенного поиска (медленнее, но точнее)
*   - tryRotate: пытаться ли поворот изображения (для разных ориентаций)
* Возвращает: Generator<DetectorResult> - поток найденных кодов
*/
static DetectorResults DetectNew(const BitMatrix& image, bool tryHarder, bool tryRotate)
{
#ifdef PRINT_DEBUG
    // Создание логгера для отладочной записи в файл
    LogMatrixWriter lmw(log, image, 1, "dm-log.pnm");
    // tryRotate = tryHarder = false;  // Отладка: можно отключить
#endif

    // История посещений для предотвращения повторной трассировки одних и тех же точек
    // Используется только в режиме tryHarder
    EdgeTracer::StateMatrix history;
    if (tryHarder)
        history = EdgeTracer::StateMatrix(image.width(), image.height());

    // Массив из 4 регрессионных линий для Scan() функции
    // Выносится сюда для предотвращения повторных аллокаций памяти
    std::array<DMRegressionLine, 4> lines;

    // Минимальный размер символа в пикселях
    // 8 модулей (минимум) * 2 пикселя на модуль = 16 пикселей
    constexpr int minSymbolSize = 8 * 2;

    // ========================================================================
    // ЦИКЛ ПО 4 НАПРАВЛЕНИЯМ СКАНИРОВАНИЯ
    // ========================================================================
    // Сканирование в 4 направлениях: влево, вправо, вверх, вниз
    // Это позволяет найти коды с разной ориентацией L-паттерна
    for (auto dir : {PointF{-1, 0}, {1, 0}, {0, -1}, {0, 1}}) {
        // Начальная точка: центр изображения
        auto center = PointI(image.width() / 2, image.height() / 2);
        
        // Стартовая позиция: смещение от центра в направлении dir
        // + minSymbolSize / 2 - начальный сдвиг для пропуска центра
        auto startPos = centered(center - center * dir + minSymbolSize / 2 * dir);

        // Очистка истории для нового направления
        history.clear();

        // ====================================================================
        // СПИРАЛЬНОЕ СКАНИРОВАНИЕ ОТ ЦЕНТРА
        // ====================================================================
        for (int i = 1;; ++i) {
            // Создание трассировщика в стартовой позиции
            EdgeTracer tracer(image, startPos, dir);
            
            // Спиральное смещение: движение перпендикулярно направлению dir
            // i / 2 * minSymbolSize - шаг спирали
            // (i & 1 ? -1 : 1) - чередование направления (влево/вправо)
            tracer.p += i / 2 * minSymbolSize * (i & 1 ? -1 : 1) * tracer.right();
            
            // Подключение истории в режиме tryHarder
            if (tryHarder)
                tracer.history = &history;

            // Проверка: если позиция за пределами изображения - конец сканирования
            if (!tracer.isIn())
                break;

            // ==================================================================
            // СКЛАДИРОВАНИЕ НАЙДЕННЫХ КОДОВ
            // ==================================================================
            DetectorResult res;
            // Scan() может найти несколько кодов из одной стартовой позиции
            while (res = Scan(tracer, lines), res.isValid())
                co_yield std::move(res);  // Генерация результата

            // В обычном режиме (не tryHarder) проверяем только центральные линии
            if (!tryHarder)
                break;
        }

        // Если tryRotate=false, проверяем только первое направление (влево)
        if (!tryRotate)
            break;
    }
}

/**
* Быстрая детекция для "чистых" изображений (DetectPure).
* Работает с монохромными изображениями, где код не повёрнут и не искажён.
* Это специализированный быстрый алгоритм для идеальных условий.
* Параметры:
*   - image: битовая матрица (чистое изображение DataMatrix)
* Возвращает: DetectorResult если код найден, пустой результат если нет
*/
static DetectorResult DetectPure(const BitMatrix& image)
{
    // Объявление переменных для ограничивающего прямоугольника
    int left, top, width, height;
    
    // Поиск ограничивающего прямоугольника (bounding box) кода
    // findBoundingBox() находит чёрную область и возвращает её координаты
    // 8 - минимальный размер для поиска (отфильтровывает шум)
    if (!image.findBoundingBox(left, top, width, height, 8))
        return {};  // Не найдено чёрной области

    // ========================================================================
    // ПРОВЕРКА ЧИСТОТЫ ИЗОБРАЖЕНИЯ
    // ========================================================================
    // DataMatrix имеет сплошные чёрные линии слева и сверху (L-паттерн)
    // Проверяем, что левая и верхняя стороны полностью чёрные (0 переходов)
    
    // Создание курсора в левом верхнем углу с направлением вниз
    BitMatrixCursorI cur(image, {left, top}, {0, 1});
    
    // Проверка левой стороны: должно быть 0 переходов (сплошная чёрная линия)
    // countEdges() подсчитывает количество чёрно-белых переходов
    if (cur.countEdges(height - 1) != 0)
        return {};  // Левая сторона не сплошная чёрная
    
    // Поворот курсора влево (теперь направление вправо)
    cur.turnLeft();
    
    // Проверка верхней стороны: должно быть 0 переходов
    if (cur.countEdges(width - 1) != 0)
        return {};  // Верхняя сторона не сплошная чёрная
    
    // Поворот курсора влево (теперь направление вниз)
    cur.turnLeft();
    
    // Подсчёт переходов по правой стороне
    // +1 потому что количество модулей = количество переходов + 1
    int dimR = cur.countEdges(height - 1) + 1;
    
    // Поворот курсора влево (теперь направление вправо)
    cur.turnLeft();
    
    // Подсчёт переходов по нижней стороне
    int dimT = cur.countEdges(width - 1) + 1;

    // ========================================================================
    // ВЫЧИСЛЕНИЕ РАЗМЕРА МОДУЛЯ
    // ========================================================================
    // Вычисление размера модуля в пикселях по X и Y
    auto modSizeX = float(width) / dimT;   // Горизонтальный размер модуля
    auto modSizeY = float(height) / dimR;  // Вертикальный размер модуля
    
    // Средний размер модуля
    auto modSize = (modSizeX + modSizeY) / 2;

    // ========================================================================
    // ПРОВЕРКА ВАЛИДНОСТИ ПАРАМЕТРОВ
    // ========================================================================
    // Проверка всех условий валидного DataMatrix:
    if (dimT % 2 != 0 ||          // dimT должно быть чётным
        dimR % 2 != 0 ||          // dimR должно быть чётным
        dimT < 10 || dimT > 144 || // Допустимый диапазон dimT
        dimR < 8 || dimR > 144 ||  // Допустимый диапазон dimR
        std::abs(modSizeX - modSizeY) > 1 ||  // Модули должны быть квадратными
        // Проверка: правый нижний угол должен быть внутри изображения
        !image.isIn(PointF{left + modSizeX / 2 + (dimT - 1) * modSize, 
                          top + modSizeY / 2 + (dimR - 1) * modSize}))
        return {};  // Одна из проверок не прошла

    // ========================================================================
    // СЭМПЛИРОВАНИЕ (ОБРЕЗКА + ПОДСАМПЛИРОВАНИЕ)
    // ========================================================================
    // Deflate() обрезает изображение и прореживает до размера dimT x dimR
    // top + modSizeY / 2, left + modSizeX / 2 - смещение к центру первого модуля
    // modSize - шаг прореживания (размер модуля в пикселях)
    return {Deflate(image, dimT, dimR, top + modSizeY / 2, left + modSizeX / 2, modSize),
            Rectangle<PointI>(left, top, width, height)};
}

/**
* Главная функция детекции DataMatrix кодов.
* Координирует три алгоритма: DetectPure(), DetectNew(), DetectOld()
* Параметры:
*   - image: битовая матрица (входное изображение)
*   - tryHarder: режим расширенного поиска (медленнее, но точнее)
*   - tryRotate: пытаться ли поворот изображения
*   - isPure: флаг чистого изображения (только DetectPure)
* Возвращает: Generator<DetectorResult> - поток найденных кодов
*/
DetectorResults Detect(const BitMatrix& image, bool tryHarder, bool tryRotate, bool isPure)
{
    // ========================================================================
    // ЭТАП 1: БЫСТРАЯ ПРОВЕРКА DetectPure()
    // ========================================================================
    // Сначала пробуем самый быстрый алгоритм DetectPure()
    // Он работает только с идеальными монохромными изображениями
    // Также DetectNew() может не справиться с символами размера 1 модуль
    if (auto r = DetectPure(image); r.isValid())
        co_yield std::move(r);  // Если нашли - возвращаем результат
    else if (!isPure) { 
        // ====================================================================
        // ЭТАП 2: ОСНОВНОЙ АЛГОРИТМ DetectNew()
        // ====================================================================
        // Если DetectPure() не сработал и это не pure изображение,
        // пробуем основной алгоритм DetectNew()
        
        bool found = false;  // Флаг успешного обнаружения
        
        // DetectNew() может вернуть несколько кодов (generator)
        for (auto&& r : DetectNew(image, tryHarder, tryRotate)) {
            found = true;  // Помечаем, что нашли хотя бы один код
            co_yield std::move(r);  // Возвращаем найденный код
        }
        
        // ====================================================================
        // ЭТАП 3: FALLBACK НА DetectOld()
        // ====================================================================
        // Если DetectNew() не нашёл ничего и включён режим tryHarder,
        // пробуем старый алгоритм DetectOld() как fallback
        if (!found && tryHarder) {
            if (auto r = DetectOld(image); r.isValid())
                co_yield std::move(r);  // Возвращаем результат старого алгоритма
        }
    }
    // Если isPure=true и DetectPure() не сработал, не пытаемся искать другие коды
}

} // namespace ZXing::DataMatrix
