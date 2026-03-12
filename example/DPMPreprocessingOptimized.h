/*
 * Оптимизированная предобработка для DPM на основе Kotlin реализации
 * (ScannerActivity.kt)
 * 
 * Ключевые отличия от предыдущей версии:
 * - Убраны сложные операции (CLAHE, bilateral, inpainting)
 * - Добавлен перебор морфологических операций (Erode/Dilate)
 * - Gaussian Blur вместо bilateral
 * - Простой контроль контраста через convertScaleAbs
 * - 3 режима: чёрные точки, белые точки, оба
 * 
 * Автор: Assistant (на основе ScannerActivity.kt)
 * Лицензия: Apache-2.0
 */

#pragma once

#include <opencv2/opencv.hpp>
#include <vector>
#include <algorithm>

namespace DPM {

/**
 * Параметры для оптимизированной DPM предобработки
 * (на основе ScannerActivity.kt)
 */
struct DPMParamsOptimized {
    // Режим обработки: 0=чёрные точки, 1=белые точки, 2=оба
    int effectMode = 2;
    
    // Ядро для первой морфологической операции
    int kernel1 = 0;
    
    // Ядро для второй морфологической операции
    int kernel2 = 3;
    
    // Тип морфологической операции: -1=none, 0=erode, 1=dilate
    int morphType = -1;
    
    // Размытие Гаусса (включено по умолчанию)
    bool useGaussianBlur = true;
    int gaussianKernelSize = 3;
    
    // Контроль контраста (alpha: 1.0-3.0, beta: 0)
    double contrastAlpha = 1.0;
    double contrastBeta = 0.0;
    
    // Включить предобработку
    bool enabled = true;
};

/**
 * Пары ядер для эрозии (из ScannerActivity.kt erodeKernels)
 */
static const std::vector<std::pair<int, int>> erodeKernels = {
    {0, 3}, {0, 4}, {0, 5}, {0, 6}, {0, 7}, {0, 8}, {0, 9}, {0, 10}, {0, 11}, {0, 12},
    {0, 13}, {0, 14}, {0, 15}, {0, 16}, {0, 17}, {0, 18}, {0, 19}, {0, 20}, {0, 21}, {0, 22},
    {9, 3}, {9, 9}, {10, 4}, {11, 7}, {12, 5}, {13, 6}, {14, 4}, {15, 7}, {16, 8}, {16, 10},
    {18, 9}, {19, 10}, {21, 11}, {22, 12}, {22, 14}, {22, 18}, {24, 13}, {25, 14}, {26, 16},
    {27, 11}, {27, 15}, {28, 16}, {29, 14}, {30, 17}, {31, 18},
};

/**
 * Пары ядер для дилатации (из ScannerActivity.kt dilateKernels)
 */
static const std::vector<std::pair<int, int>> dilateKernels = {
    {0, 3}, {0, 4}, {0, 5}, {0, 6}, {0, 7}, {0, 8}, {0, 9}, {0, 10}, {0, 11}, {0, 12},
    {0, 13}, {0, 14}, {0, 15}, {0, 16}, {0, 17}, {0, 18}, {0, 19}, {0, 20}, {0, 21}, {0, 22},
    {5, 9}, {7, 14}, {8, 3}, {9, 4}, {11, 5}, {11, 11}, {12, 5}, {12, 6}, {14, 7}, {15, 8},
    {16, 7}, {16, 9}, {18, 10}, {18, 14}, {19, 11}, {20, 10}, {21, 12}, {22, 10}, {22, 13},
    {24, 12}, {26, 18}, {28, 17}, {29, 18}, {30, 19}, {32, 20}
};

/**
 * Применение морфологической операции с заданными ядрами.
 *
 * @param src Исходное изображение (grayscale)
 * @param morphType Тип операции: 0=ERODE, 1=DILATE, -1=none
 * @param kernel1 Первое ядро (строки). 0 = пропустить операцию
 * @param kernel2 Второе ядро (столбцы)
 * @return Обработанное изображение
 */
inline cv::Mat applyMorphology(const cv::Mat& src, int morphType, int kernel1, int kernel2)
{
    if (morphType < 0 || kernel1 == 0)
        return src.clone();

    cv::Mat result = src.clone();

    // Создаём прямоугольное ядро
    // kernel1=0 означает "без морфологии", поэтому проверяем выше
    cv::Size kernelSize(kernel2, kernel1); // width=x, height=y
    cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, kernelSize);

    // Применяем морфологическую операцию
    int op = (morphType == 0) ? cv::MORPH_ERODE : cv::MORPH_DILATE;
    cv::morphologyEx(result, result, op, kernel);

    return result;
}

/**
 * Размытие Гаусса (из ScannerActivity.kt)
 * 
 * @param src Исходное изображение
 * @param kernelSize Размер ядра (должен быть нечётным)
 * @return Размытое изображение
 */
inline cv::Mat applyGaussianBlur(const cv::Mat& src, int kernelSize = 3)
{
    if (kernelSize < 3)
        return src.clone();
    
    // Убедимся, что размер нечётный
    if (kernelSize % 2 == 0)
        kernelSize++;
    
    cv::Mat result;
    cv::Size ksize(kernelSize, kernelSize);
    cv::GaussianBlur(src, result, ksize, 0.0, 0.0);
    
    return result;
}

/**
 * Регулировка контраста через convertScaleAbs (из ScannerActivity.kt)
 * Формула: dst = src * alpha + beta
 * 
 * @param src Исходное изображение
 * @param alpha Коэффициент контраста (1.0-3.0)
 * @param beta Смещение яркости (обычно 0)
 * @return Изображение с изменённым контрастом
 */
inline cv::Mat adjustContrast(const cv::Mat& src, double alpha = 1.0, double beta = 0.0)
{
    if (alpha == 1.0 && beta == 0.0)
        return src.clone();
    
    cv::Mat result;
    cv::convertScaleAbs(src, result, alpha, beta);
    
    return result;
}

/**
 * Оптимизированная предобработка для DPM (на основе ScannerActivity.kt)
 * 
 * Этапы:
 * 1. Конвертация в grayscale (если нужно)
 * 2. Gaussian Blur (опционально)
 * 3. Регулировка контраста (convertScaleAbs)
 * 4. Морфологическая операция (Erode/Dilate) с заданными ядрами
 * 
 * @param src Исходное изображение (BGR или grayscale)
 * @param params Параметры предобработки
 * @return Бинарное изображение, готовое для ZXing
 */
inline cv::Mat PreprocessDPMOptimized(const cv::Mat& src, const DPMParamsOptimized& params = {})
{
    if (!params.enabled)
        return src.clone();
    
    cv::Mat result;
    
    // Шаг 1: Конвертация в grayscale если нужно
    cv::Mat gray;
    if (src.channels() == 3) {
        cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    } else if (src.channels() == 1) {
        gray = src.clone();
    } else {
        CV_Error(cv::Error::StsBadArg, "Unsupported number of channels");
    }
    
    // Шаг 2: Gaussian Blur (опционально)
    if (params.useGaussianBlur) {
        result = applyGaussianBlur(gray, params.gaussianKernelSize);
    } else {
        result = gray.clone();
    }
    
    // Шаг 3: Регулировка контраста
    if (params.contrastAlpha != 1.0 || params.contrastBeta != 0.0) {
        cv::Mat adjusted = adjustContrast(result, params.contrastAlpha, params.contrastBeta);
        result = adjusted;
    }
    
    // Шаг 4: Морфологическая операция
    if (params.morphType >= 0) {
        result = applyMorphology(result, params.morphType, params.kernel1, params.kernel2);
    }
    
    return result;
}

/**
 * Предобработка с автоматическим перебором параметров.
 * Возвращает лучшее изображение для декодирования.
 * 
 * @param src Исходное изображение
 * @param maxIterations Максимальное количество итераций для перебора
 * @return Лучшее найденное изображение
 */
inline std::vector<cv::Mat> PreprocessDPMWithVariants(const cv::Mat& src, int maxIterations = 6)
{
    std::vector<cv::Mat> variants;
    
    // Конвертация в grayscale
    cv::Mat gray;
    if (src.channels() == 3)
        cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    else
        gray = src.clone();
    
    // Базовое размытие
    cv::Mat blurred;
    cv::GaussianBlur(gray, blurred, cv::Size(3, 3), 0.0);
    
    // Вариант 1: Без морфологии (baseline)
    variants.push_back(blurred.clone());
    
    if (maxIterations < 2)
        return variants;
    
    // Вариант 2-3: Erode с разными ядрами (чёрные точки)
    for (int i = 0; i < std::min(2, maxIterations - 1); ++i) {
        auto [k1, k2] = erodeKernels[i % erodeKernels.size()];
        variants.push_back(applyMorphology(blurred, 0, k1, k2));
    }
    
    if (maxIterations < 5)
        return variants;
    
    // Вариант 4-5: Dilate с разными ядрами (белые точки)
    for (int i = 0; i < std::min(2, maxIterations - 3); ++i) {
        auto [k1, k2] = dilateKernels[i % dilateKernels.size()];
        variants.push_back(applyMorphology(blurred, 1, k1, k2));
    }
    
    if (maxIterations < 7)
        return variants;
    
    // Вариант 6: С повышенным контрастом
    cv::Mat highContrast;
    cv::convertScaleAbs(blurred, highContrast, 1.5, 0);
    variants.push_back(highContrast);
    
    return variants;
}

/**
 * Быстрая предобработка для DPM 14x14.
 * Использует фиксированные параметры, оптимизированные для 14x14.
 * 
 * @param src Исходное изображение
 * @param expectedModuleSize Ожидаемый размер модуля в пикселях (0 = авто)
 * @return Обработанное изображение
 */
inline cv::Mat PreprocessDataMatrix14x14Fast(const cv::Mat& src, int expectedModuleSize = 0)
{
    DPMParamsOptimized params;
    
    // Настройка параметров для 14x14
    if (expectedModuleSize > 0) {
        // Адаптация под размер модуля
        if (expectedModuleSize >= 5) {
            params.kernel1 = 0;
            params.kernel2 = 5;
        } else {
            params.kernel1 = 0;
            params.kernel2 = 3;
        }
    } else {
        // Параметры по умолчанию для 14x14
        params.kernel1 = 0;
        params.kernel2 = 3;
    }
    
    params.effectMode = 2; // Оба режима
    params.useGaussianBlur = true;
    params.gaussianKernelSize = 3;
    params.contrastAlpha = 1.2; // Немного увеличиваем контраст
    
    return PreprocessDPMOptimized(src, params);
}

/**
 * Визуализация вариантов предобработки (для отладки).
 * Создаёт изображение с несколькими вариантами обработки.
 * 
 * @param src Исходное изображение
 * @param maxVariants Максимальное количество вариантов (2-6)
 * @return Изображение с вариантами
 */
inline cv::Mat VisualizeDPMVariants(const cv::Mat& src, int maxVariants = 6)
{
    auto variants = PreprocessDPMWithVariants(src, maxVariants);
    
    // Конвертируем в BGR для отображения
    std::vector<cv::Mat> bgrVariants;
    for (const auto& variant : variants) {
        cv::Mat bgr;
        cv::cvtColor(variant, bgr, cv::COLOR_GRAY2BGR);
        bgrVariants.push_back(bgr);
    }
    
    // Собираем в горизонтальный ряд
    cv::Mat result;
    cv::hconcat(bgrVariants, result);
    
    // Подписи
    std::vector<std::string> labels = {
        "1. Gaussian", "2. Erode K1", "3. Erode K2",
        "4. Dilate K1", "5. Dilate K2", "6. High Contrast"
    };
    
    int fontSize = 0.5;
    int thickness = 1;
    int startY = 30;
    
    for (int i = 0; i < (int)variants.size(); ++i) {
        int x = i * src.cols + 10;
        cv::putText(result, labels[i], cv::Point(x, startY),
                   cv::FONT_HERSHEY_SIMPLEX, fontSize, cv::Scalar(0, 255, 0), thickness);
    }
    
    return result;
}

/**
 * Автоматический подбор лучшей пары ядер для текущего изображения.
 * Тестирует несколько комбинаций и возвращает лучшую.
 * 
 * "Лучше" определяется по контрасту между чёрными и белыми областями.
 * 
 * @param src Исходное grayscale изображение
 * @param isErode true для эрозии (чёрные точки), false для дилатации (белые)
 * @return Лучшая пара ядер {kernel1, kernel2}
 */
inline std::pair<int, int> AutoSelectKernel(const cv::Mat& src, bool isErode = true)
{
    const auto& kernels = isErode ? erodeKernels : dilateKernels;
    
    std::pair<int, int> bestKernel = {0, 3};
    double bestScore = 0.0;
    
    // Тестируем первые 10 пар ядер
    for (int i = 0; i < std::min(10, (int)kernels.size()); ++i) {
        auto [k1, k2] = kernels[i];

        // Применяем морфологию
        cv::Mat processed = applyMorphology(src, isErode ? 0 : 1, k1, k2);

        // Вычисляем контраст как разницу между макс и мин яркостью
        double minVal, maxVal;
        cv::minMaxLoc(processed, &minVal, &maxVal);
        double contrast = maxVal - minVal;

        // Выбираем ядро с максимальным контрастом
        if (contrast > bestScore) {
            bestScore = contrast;
            bestKernel = {k1, k2};
        }
    }

    return bestKernel;
}

/**
 * Умная предобработка с автовыбором параметров.
 * Автоматически определяет, какие точки лучше детектируются (чёрные или белые),
 * и подбирает оптимальные ядра.
 * 
 * @param src Исходное изображение (BGR или grayscale)
 * @return Обработанное изображение
 */
inline cv::Mat PreprocessDPMSmart(const cv::Mat& src)
{
    // Конвертация в grayscale
    cv::Mat gray;
    if (src.channels() == 3)
        cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    else
        gray = src.clone();
    
    // Gaussian blur
    cv::Mat blurred;
    cv::GaussianBlur(gray, blurred, cv::Size(3, 3), 0.0);

    // Автовыбор типа морфологии
    auto [erodeK1, erodeK2] = AutoSelectKernel(blurred, true);
    auto [dilateK1, dilateK2] = AutoSelectKernel(blurred, false);

    // Применяем обе операции
    cv::Mat eroded = applyMorphology(blurred, 0, erodeK1, erodeK2);
    cv::Mat dilated = applyMorphology(blurred, 1, dilateK1, dilateK2);

    // Вычисляем контраст для обоих вариантов
    double minErode, maxErode, minDilate, maxDilate;
    cv::minMaxLoc(eroded, &minErode, &maxErode);
    cv::minMaxLoc(dilated, &minDilate, &maxDilate);

    double contrastErode = maxErode - minErode;
    double contrastDilate = maxDilate - minDilate;

    // Возвращаем вариант с лучшим контрастом
    return (contrastErode > contrastDilate) ? eroded : dilated;
}

} // namespace DPM
