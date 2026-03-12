/*
 * DPM (Direct Part Mark) Preprocessing for Metal Surfaces
 * Предобработка для чтения DataMatrix кодов на металлических поверхностях
 * с выбитыми точками, бликами и сложным освещением.
 * 
 * Автор: Assistant
 * Лицензия: Apache-2.0
 */

#pragma once

#include <opencv2/opencv.hpp>
#include <algorithm>
#include <cmath>

namespace DPM {

/**
 * Параметры предобработки для DPM-маркировки
 */
struct PreprocessingParams {
    // Размер окна для адаптивной бинаризации (должен быть нечётным)
    int adaptiveThresholdBlockSize = 15;
    
    // Константа для адаптивной бинаризации (C в формуле: threshold = mean - C)
    double adaptiveThresholdC = 5.0;
    
    // Размер ядра морфологических операций
    int morphKernelSize = 3;
    
    // Тип морфологической операции: 0=none, 1=close, 2=open, 3=close+open
    int morphOperation = 1;
    
    // Порог для детекции бликов (0-255)
    int highlightThreshold = 240;
    
    // Размер окна для inpainting бликов
    int highlightInpaintRadius = 3;
    
    // Сила bilateral фильтра (сохраняет края)
    double bilateralFilterSigma = 50.0;
    
    // Включить предобработку
    bool enabled = true;
};

/**
 * Удаление бликов с металлической поверхности.
 * Заменяет яркие пиксели (блики) на медианное значение окрестности.
 * 
 * @param src Исходное изображение (grayscale или BGR)
 * @param threshold Порог яркости для детекции бликов
 * @param radius Радиус окрестности для inpainting
 * @return Изображение с удалёнными бликами
 */
inline cv::Mat RemoveHighlights(const cv::Mat& src, int threshold = 240, int radius = 3)
{
    cv::Mat result = src.clone();
    
    // Создаём маску бликов
    cv::Mat mask;
    if (src.channels() == 1) {
        // Grayscale: просто пороговая обработка
        cv::threshold(src, mask, threshold, 255, cv::THRESH_BINARY);
    } else {
        // Цветное: конвертируем в grayscale для детекции
        cv::Mat gray;
        cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
        cv::threshold(gray, mask, threshold, 255, cv::THRESH_BINARY);
    }
    
    // Находим контуры бликов
    std::vector<std::vector<cv::Point>> contours;
    std::vector<cv::Vec4i> hierarchy;
    cv::findContours(mask, contours, hierarchy, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    
    // Для каждого блика заполняем медианным значением
    for (const auto& contour : contours) {
        // Пропускаем слишком маленькие и слишком большие области
        double area = cv::contourArea(contour);
        if (area < 10 || area > src.total() * 0.5)
            continue;
        
        // Создаём маску для текущего блика
        cv::Mat blobMask = cv::Mat::zeros(src.size(), CV_8UC1);
        cv::drawContours(blobMask, std::vector<std::vector<cv::Point>>{contour}, -1, 
                        cv::Scalar(255), cv::FILLED);
        
        // Расширяем маску для плавного перехода
        cv::dilate(blobMask, blobMask, cv::getStructuringElement(cv::MORPH_ELLIPSE, 
                        cv::Size(radius * 2 + 1, radius * 2 + 1)));
        
        // Заполняем блик с помощью inpainting
        if (src.channels() == 1) {
            cv::inpaint(src, blobMask, result, radius, cv::INPAINT_TELEA);
        } else {
            cv::inpaint(src, blobMask, result, radius, cv::INPAINT_TELEA);
        }
    }
    
    return result;
}

/**
 * Адаптивная бинаризация по методу Сауvola/Брэдли.
 * Хорошо работает с неравномерным освещением.
 * 
 * @param src Исходное grayscale изображение
 * @param blockSize Размер окрестности для вычисления локального порога (нечётное)
 * @param C Константа для вычисления порога
 * @return Бинарное изображение
 */
inline cv::Mat AdaptiveThreshold(const cv::Mat& src, int blockSize = 15, double C = 5.0)
{
    CV_Assert(src.channels() == 1);
    CV_Assert(blockSize % 2 == 1);
    
    cv::Mat result;
    
    // Метод 1: Адаптивная бинаризация OpenCV (среднее значение)
    cv::adaptiveThreshold(src, result, 255, 
                         cv::ADAPTIVE_THRESH_MEAN_C, 
                         cv::THRESH_BINARY, 
                         blockSize, C);
    
    return result;
}

/**
 * Адаптивная бинаризация с использованием локального стандартного отклонения
 * (улучшенная версия Саувола).
 * 
 * @param src Исходное grayscale изображение
 * @param blockSize Размер окна для статистики
 * @param k Коэффициент k (обычно 0.2-0.5)
 * @param R Динамический диапазон (обычно 128 для 8-бит)
 * @return Бинарное изображение
 */
inline cv::Mat SauvolaThreshold(const cv::Mat& src, int blockSize = 15, 
                                double k = 0.3, double R = 128.0)
{
    CV_Assert(src.channels() == 1);
    CV_Assert(src.depth() == CV_8U);
    CV_Assert(blockSize % 2 == 1);
    
    cv::Mat result = cv::Mat::zeros(src.size(), CV_8UC1);
    
    // Вычисляем локальное среднее и стандартное отклонение
    cv::Mat mean, stddev;
    cv::blur(src, mean, cv::Size(blockSize, blockSize));
    cv::blur(src.mul(src), stddev, cv::Size(blockSize, blockSize));
    cv::sqrt(stddev - mean.mul(mean), stddev);
    
    // Вычисляем порог по формуле Саувола:
    // T = mean * (1 + k * (stddev / R - 1))
    cv::Mat thresholdMat = mean.mul(1.0 + k * (stddev / R - 1.0));

    // Бинаризация с использованием поэлементного сравнения
    // threshold() не принимает Mat как порог, поэтому используем compare
    cv::compare(src, thresholdMat, result, cv::CMP_GT);
    result = result * 255; // Конвертируем 0/1 в 0/255

    return result;
}

/**
 * Морфологические операции для улучшения бинарного изображения.
 * 
 * @param src Бинарное изображение
 * @param kernelSize Размер ядра
 * @param operation Тип операции: 0=none, 1=close, 2=open, 3=both
 * @return Обработанное изображение
 */
inline cv::Mat MorphologicalOperations(const cv::Mat& src, int kernelSize = 3, int operation = 1)
{
    CV_Assert(src.channels() == 1);
    
    if (operation == 0)
        return src.clone();
    
    cv::Mat result = src.clone();
    cv::Mat kernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, 
                                               cv::Size(kernelSize, kernelSize));
    
    if (operation == 1 || operation == 3) {
        // Закрытие: заполняет мелкие дыры внутри объектов
        cv::morphologyEx(result, result, cv::MORPH_CLOSE, kernel);
    }
    
    if (operation == 2 || operation == 3) {
        // Открытие: удаляет мелкие шумовые объекты
        cv::morphologyEx(result, result, cv::MORPH_OPEN, kernel);
    }
    
    return result;
}

/**
 * Bilateral фильтр для сглаживания с сохранением краёв.
 * Полезен для удаления шума при сохранении чёткости границ точек.
 * 
 * @param src Исходное изображение
 * @param sigmaSigma Сила сглаживания (50-100 для DPM)
 * @return Отфильтрованное изображение
 */
inline cv::Mat BilateralFilter(const cv::Mat& src, double sigmaSigma = 50.0)
{
    // Параметры: d=0 (авто), sigmaColor, sigmaSpace
    cv::Mat result;
    cv::bilateralFilter(src, result, 0, sigmaSigma, sigmaSigma / 2);
    return result;
}

/**
 * Усиление контраста с помощью CLAHE (Contrast Limited Adaptive Histogram Equalization).
 * 
 * @param src Grayscale изображение
 * @param clipLimit Ограничение контраста (2-4)
 * @param tileSize Размер плитки для адаптивной эквализации
 * @return Изображение с улучшенным контрастом
 */
inline cv::Mat EnhanceContrastCLAHE(const cv::Mat& src, double clipLimit = 3.0, 
                                    cv::Size tileSize = cv::Size(8, 8))
{
    CV_Assert(src.channels() == 1);
    
    cv::Ptr<cv::CLAHE> clahe = cv::createCLAHE(clipLimit, tileSize);
    cv::Mat result;
    clahe->apply(src, result);
    
    return result;
}

/**
 * Детекция и усиление краёв с помощью фильтра Габора.
 * Полезно для выделения границ точек в DPM.
 * 
 * @param src Grayscale изображение
 * @param theta Угол ориентации фильтра (0 = горизонтально)
 * @param lambda Длина волны (размер признаков)
 * @return Изображение с выделенными краями
 */
inline cv::Mat GaborFilter(const cv::Mat& src, double theta = 0, double lambda = 10.0)
{
    CV_Assert(src.channels() == 1);
    
    double sigma = lambda * 0.5;
    double gamma = 0.5; // Aspect ratio
    
    cv::Mat kernel = cv::getGaborKernel(cv::Size(21, 21), sigma, theta, lambda, gamma, 0, CV_32F);
    
    cv::Mat result;
    cv::filter2D(src, result, CV_8UC1, kernel);
    
    return result;
}

/**
 * Полный конвейер предобработки для DPM-маркировки на металле.
 * 
 * Этапы:
 * 1. Конвертация в grayscale (если нужно)
 * 2. Bilateral фильтр (сохранение краёв + удаление шума)
 * 3. Удаление бликов (inpainting)
 * 4. Усиление контраста (CLAHE)
 * 5. Адаптивная бинаризация (Sauvola/Bradley)
 * 6. Морфологические операции (закрытие дыр)
 * 
 * @param src Исходное изображение (BGR или grayscale)
 * @param params Параметры предобработки
 * @return Бинарное изображение, готовое для ZXing
 */
inline cv::Mat PreprocessDPM(const cv::Mat& src, const PreprocessingParams& params = {})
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
        // Неожиданное количество каналов
        CV_Error(cv::Error::StsBadArg, "Unsupported number of channels");
    }
    
    // Шаг 2: Bilateral фильтр для сглаживания с сохранением краёв
    cv::Mat filtered;
    BilateralFilter(gray, params.bilateralFilterSigma).copyTo(filtered);
    
    // Шаг 3: Удаление бликов
    cv::Mat noHighlights = RemoveHighlights(filtered, 
                                            params.highlightThreshold, 
                                            params.highlightInpaintRadius);
    
    // Шаг 4: Усиление контраста (CLAHE)
    cv::Mat enhanced = EnhanceContrastCLAHE(noHighlights, 3.0, cv::Size(8, 8));
    
    // Шаг 5: Адаптивная бинаризация
    // Используем комбинированный подход: Sauvola + обычная адаптивная
    cv::Mat binary;
    
    // Вариант A: Простая адаптивная бинаризация
    binary = AdaptiveThreshold(enhanced, params.adaptiveThresholdBlockSize, 
                               params.adaptiveThresholdC);
    
    // Вариант B: Sauvola (раскомментировать для лучшего качества)
    // binary = SauvolaThreshold(enhanced, params.adaptiveThresholdBlockSize, 0.3, 128.0);
    
    // Шаг 6: Морфологические операции
    result = MorphologicalOperations(binary, params.morphKernelSize, params.morphOperation);
    
    return result;
}

/**
 * Специализированная предобработка для DataMatrix 14x14.
 * Оптимизирована для известного размера символа.
 * 
 * @param src Исходное изображение
 * @param expectedModuleSize Ожидаемый размер модуля в пикселях (0 = авто)
 * @param params Параметры предобработки
 * @return Бинарное изображение
 */
inline cv::Mat PreprocessDataMatrix14x14(const cv::Mat& src, int expectedModuleSize = 0,
                                         const PreprocessingParams& params = {})
{
    PreprocessingParams localParams = params;
    
    // Настройка параметров для 14x14
    if (expectedModuleSize > 0) {
        // Адаптация размера ядра под размер модуля
        localParams.morphKernelSize = std::max(3, expectedModuleSize / 2);
        localParams.adaptiveThresholdBlockSize = expectedModuleSize * 2 + 1;
        localParams.highlightInpaintRadius = std::max(2, expectedModuleSize / 3);
    } else {
        // Параметры по умолчанию для типичного разрешения
        localParams.morphKernelSize = 3;
        localParams.adaptiveThresholdBlockSize = 15;
        localParams.highlightInpaintRadius = 3;
    }
    
    return PreprocessDPM(src, localParams);
}

/**
 * Визуализация этапов предобработки (для отладки).
 * Создаёт изображение с 6 панелями, показывающими каждый этап.
 * 
 * @param src Исходное изображение
 * @param params Параметры предобработки
 * @return Изображение с визуализацией этапов
 */
inline cv::Mat VisualizePreprocessingStages(const cv::Mat& src, 
                                           const PreprocessingParams& params = {})
{
    cv::Mat gray, filtered, noHighlights, enhanced, binary, morph;
    
    // Конвертация в grayscale
    if (src.channels() == 3)
        cv::cvtColor(src, gray, cv::COLOR_BGR2GRAY);
    else
        gray = src.clone();
    
    // Этапы
    BilateralFilter(gray, params.bilateralFilterSigma).copyTo(filtered);
    noHighlights = RemoveHighlights(filtered, params.highlightThreshold, 
                                    params.highlightInpaintRadius);
    enhanced = EnhanceContrastCLAHE(noHighlights, 3.0, cv::Size(8, 8));
    binary = AdaptiveThreshold(enhanced, params.adaptiveThresholdBlockSize, 
                               params.adaptiveThresholdC);
    morph = MorphologicalOperations(binary, params.morphKernelSize, params.morphOperation);
    
    // Конвертация в BGR для отображения
    cv::Mat grayBGR, filteredBGR, noHighlightsBGR, enhancedBGR, binaryBGR, morphBGR;
    cv::cvtColor(gray, grayBGR, cv::COLOR_GRAY2BGR);
    cv::cvtColor(filtered, filteredBGR, cv::COLOR_GRAY2BGR);
    cv::cvtColor(noHighlights, noHighlightsBGR, cv::COLOR_GRAY2BGR);
    cv::cvtColor(enhanced, enhancedBGR, cv::COLOR_GRAY2BGR);
    cv::cvtColor(binary, binaryBGR, cv::COLOR_GRAY2BGR);
    cv::cvtColor(morph, morphBGR, cv::COLOR_GRAY2BGR);
    
    // Создание сетки 2x3
    cv::Mat result;
    cv::hconcat(grayBGR, filteredBGR, result);
    cv::Mat row2;
    cv::hconcat(noHighlightsBGR, enhancedBGR, row2);
    cv::Mat row3;
    cv::hconcat(binaryBGR, morphBGR, row3);
    
    cv::Mat fullResult;
    cv::vconcat(result, row2, fullResult);
    cv::vconcat(fullResult, row3, result);
    
    // Подписи
    std::vector<std::string> labels = {
        "1. Grayscale", "2. Bilateral Filter",
        "3. Remove Highlights", "4. CLAHE",
        "5. Adaptive Threshold", "6. Morphology"
    };
    
    int fontSize = 0.6;
    int thickness = 2;
    int baseline = 0;
    
    for (int i = 0; i < 6; ++i) {
        int row = i / 3;
        int col = i % 3;
        int x = col * src.cols + 10;
        int y = row * src.rows + 30;
        
        cv::putText(result, labels[i], cv::Point(x, y), 
                   cv::FONT_HERSHEY_DUPLEX, fontSize, cv::Scalar(0, 255, 0), thickness);
    }
    
    return result;
}

} // namespace DPM
