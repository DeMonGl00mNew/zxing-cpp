/*
 * Расширенные утилиты для DPM (Direct Part Mark)
 * 
 * Дополнительные функции для:
 * - Калибровки параметров под конкретную поверхность
 * - Пакетной обработки изображений
 * - Статистики успешности декодирования
 * 
 * Автор: Assistant
 * Лицензия: Apache-2.0
 */

#pragma once

#include "DPMPreprocessing.h"
#include "ReadBarcode.h"

#include <opencv2/opencv.hpp>
#include <vector>
#include <string>
#include <chrono>
#include <fstream>
#include <iomanip>

namespace DPM {

/**
 * Результат калибровки параметров
 */
struct CalibrationResult {
    PreprocessingParams bestParams;
    int successCount = 0;
    int totalCount = 0;
    double successRate = 0.0;
    double avgDecodeTime = 0.0;
};

/**
 * Результат декодирования одного изображения
 */
struct DecodeResult {
    bool success = false;
    std::string text;
    ZXing::BarcodeFormat format;
    double processingTime = 0.0; // мс
    cv::Mat processedImage;
};

/**
 * Структура для хранения статистики
 */
struct Statistics {
    int totalImages = 0;
    int successful = 0;
    int failed = 0;
    double avgTime = 0.0;
    double minTime = INFINITY;
    double maxTime = 0.0;
    std::vector<std::string> successTexts;
    std::vector<std::string> failedFiles;
};

/**
 * Пакетная обработка изображений с заданными параметрами.
 * 
 * @param imagePaths Пути к изображениям
 * @param params Параметры предобработки
 * @param readerOptions Опции ZXing
 * @return Статистика обработки
 */
inline Statistics BatchProcess(const std::vector<std::string>& imagePaths,
                               const PreprocessingParams& params,
                               const ZXing::ReaderOptions& readerOptions = {})
{
    Statistics stats;
    stats.totalImages = imagePaths.size();
    
    std::cout << "Пакетная обработка " << imagePaths.size() << " изображений...\n";
    std::cout << "Параметры:\n";
    std::cout << "  morphKernelSize: " << params.morphKernelSize << "\n";
    std::cout << "  adaptiveBlockSize: " << params.adaptiveThresholdBlockSize << "\n";
    std::cout << "  highlightThreshold: " << params.highlightThreshold << "\n\n";
    
    for (const auto& path : imagePaths) {
        cv::Mat image = cv::imread(path);
        if (image.empty()) {
            std::cerr << "  [!] Не удалось загрузить: " << path << "\n";
            stats.failedFiles.push_back(path);
            stats.failed++;
            continue;
        }
        
        auto start = std::chrono::high_resolution_clock::now();
        
        // Предобработка
        cv::Mat processed = PreprocessDPM(image, params);
        
        // Декодирование
        ZXing::ImageView imageView(processed.data, processed.cols, processed.rows,
                                   ZXing::ImageFormat::Lum);
        auto barcodes = ZXing::ReadBarcodes(imageView, readerOptions);
        
        auto end = std::chrono::high_resolution_clock::now();
        double timeMs = std::chrono::duration<double, std::milli>(end - start).count();
        
        if (!barcodes.empty()) {
            stats.successful++;
            stats.successTexts.push_back(barcodes[0].text());
            std::cout << "  [✓] " << path << " -> " << barcodes[0].text() 
                      << " (" << timeMs << " мс)\n";
        } else {
            stats.failed++;
            stats.failedFiles.push_back(path);
            std::cout << "  [✗] " << path << " (не найдено)\n";
        }
        
        // Обновление статистики времени
        stats.avgTime += timeMs;
        stats.minTime = std::min(stats.minTime, timeMs);
        stats.maxTime = std::max(stats.maxTime, timeMs);
    }
    
    if (stats.successful > 0)
        stats.avgTime /= stats.successful;
    else
        stats.avgTime = 0.0;
    
    // Вывод итогов
    std::cout << "\n=== Результаты ===\n";
    std::cout << "Успешно: " << stats.successful << "/" << stats.totalImages 
              << " (" << (100.0 * stats.successful / stats.totalImages) << "%)\n";
    std::cout << "Среднее время: " << stats.avgTime << " мс\n";
    std::cout << "Мин/Макс время: " << stats.minTime << "/" << stats.maxTime << " мс\n";
    
    if (!stats.failedFiles.empty()) {
        std::cout << "\nНеудачи:\n";
        for (const auto& file : stats.failedFiles)
            std::cout << "  - " << file << "\n";
    }
    
    return stats;
}

/**
 * Калибровка параметров на наборе тестовых изображений.
 * Перебирает комбинации параметров и находит оптимальную.
 * 
 * @param imagePaths Пути к тестовым изображениям
 * @param expectedText Ожидаемый текст (пустой = любой)
 * @return Лучшие параметры
 */
inline CalibrationResult CalibrateParameters(const std::vector<std::string>& imagePaths,
                                             const std::string& expectedText = "")
{
    CalibrationResult bestResult;
    
    // Диапазоны параметров для перебора
    std::vector<int> morphSizes = {3, 5, 7};
    std::vector<int> adaptiveSizes = {11, 15, 21, 31};
    std::vector<int> highlightThresholds = {200, 220, 240, 250};
    
    int totalCombinations = morphSizes.size() * adaptiveSizes.size() * highlightThresholds.size();
    int currentCombination = 0;
    
    std::cout << "Калибровка параметров (" << totalCombinations << " комбинаций)...\n\n";
    
    for (int morphSize : morphSizes) {
        for (int adaptiveSize : adaptiveSizes) {
            for (int highlightThr : highlightThresholds) {
                currentCombination++;
                
                PreprocessingParams params;
                params.morphKernelSize = morphSize;
                params.adaptiveThresholdBlockSize = adaptiveSize;
                params.highlightThreshold = highlightThr;
                params.morphOperation = 1; // Close
                params.bilateralFilterSigma = 50.0;
                
                // Тестируем на всех изображениях
                int successCount = 0;
                double totalTime = 0.0;
                
                for (const auto& path : imagePaths) {
                    cv::Mat image = cv::imread(path);
                    if (image.empty())
                        continue;
                    
                    auto start = std::chrono::high_resolution_clock::now();
                    
                    cv::Mat processed = PreprocessDPM(image, params);
                    ZXing::ImageView imageView(processed.data, processed.cols, processed.rows,
                                               ZXing::ImageFormat::Lum);
                    auto barcodes = ZXing::ReadBarcodes(imageView);
                    
                    auto end = std::chrono::high_resolution_clock::now();
                    double timeMs = std::chrono::duration<double, std::milli>(end - start).count();
                    
                    if (!barcodes.empty()) {
                        if (expectedText.empty() || barcodes[0].text() == expectedText) {
                            successCount++;
                            totalTime += timeMs;
                        }
                    }
                }
                
                // Проверяем, лучше ли текущий результат
                if (successCount > bestResult.successCount ||
                    (successCount == bestResult.successCount && 
                     totalTime < bestResult.avgTime * bestResult.successCount)) {
                    
                    bestResult.bestParams = params;
                    bestResult.successCount = successCount;
                    bestResult.totalCount = imagePaths.size();
                    bestResult.successRate = 100.0 * successCount / imagePaths.size();
                    bestResult.avgTime = successCount > 0 ? totalTime / successCount : 0.0;
                    
                    std::cout << "[" << currentCombination << "/" << totalCombinations << "] "
                              << "Новый лидер: morph=" << morphSize 
                              << ", adaptive=" << adaptiveSize 
                              << ", highlight=" << highlightThr
                              << " -> " << bestResult.successRate << "%\n";
                }
            }
        }
    }
    
    std::cout << "\n=== Лучшая конфигурация ===\n";
    std::cout << "morphKernelSize: " << bestResult.bestParams.morphKernelSize << "\n";
    std::cout << "adaptiveBlockSize: " << bestResult.bestParams.adaptiveThresholdBlockSize << "\n";
    std::cout << "highlightThreshold: " << bestResult.bestParams.highlightThreshold << "\n";
    std::cout << "Успешность: " << bestResult.successRate << "%\n";
    std::cout << "Среднее время: " << bestResult.avgTime << " мс\n";
    
    return bestResult;
}

/**
 * Сохранение статистики в CSV файл.
 * 
 * @param stats Статистика обработки
 * @param filename Имя файла
 */
inline void SaveStatisticsToCSV(const Statistics& stats, const std::string& filename)
{
    std::ofstream file(filename);
    
    file << "metric,value\n";
    file << "total_images," << stats.totalImages << "\n";
    file << "successful," << stats.successful << "\n";
    file << "failed," << stats.failed << "\n";
    file << "success_rate," << (100.0 * stats.successful / stats.totalImages) << "\n";
    file << "avg_time_ms," << stats.avgTime << "\n";
    file << "min_time_ms," << stats.minTime << "\n";
    file << "max_time_ms," << stats.maxTime << "\n";
    
    file << "\nfailed_files\n";
    for (const auto& f : stats.failedFiles)
        file << f << "\n";
    
    file.close();
    std::cout << "Статистика сохранена: " << filename << "\n";
}

/**
 * Создание мозаики из этапов предобработки для нескольких изображений.
 * 
 * @param imagePaths Пути к изображениям
 * @param params Параметры предобработки
 * @param outputFile Имя выходного файла
 */
inline void CreatePreprocessingMosaic(const std::vector<std::string>& imagePaths,
                                      const PreprocessingParams& params,
                                      const std::string& outputFile)
{
    const int cols = 6; // Количество этапов
    const int rows = imagePaths.size();
    
    std::vector<cv::Mat> allStages;
    int stageWidth = 0, stageHeight = 0;
    
    for (const auto& path : imagePaths) {
        cv::Mat image = cv::imread(path);
        if (image.empty())
            continue;
        
        // Получаем визуализацию этапов
        cv::Mat stages = VisualizePreprocessingStages(image, params);
        
        if (stageWidth == 0) {
            stageWidth = stages.cols / cols;
            stageHeight = stages.rows;
        }
        
        // Разрезаем на отдельные этапы
        for (int i = 0; i < cols; ++i) {
            cv::Mat stage = stages(cv::Rect(i * stageWidth, 0, stageWidth, stageHeight));
            allStages.push_back(stage.clone());
        }
    }
    
    // Собираем мозаику
    std::vector<cv::Mat> rowImages;
    std::vector<cv::Mat> mosaicRows;
    
    for (size_t i = 0; i < allStages.size(); ++i) {
        rowImages.push_back(allStages[i]);
        
        if ((i + 1) % cols == 0) {
            cv::Mat row;
            cv::hconcat(rowImages, row);
            mosaicRows.push_back(row);
            rowImages.clear();
        }
    }
    
    cv::Mat mosaic;
    cv::vconcat(mosaicRows, mosaic);
    
    // Добавляем подписи
    std::vector<std::string> labels = {
        "Gray", "Bilateral", "No Highlights", "CLAHE", "Threshold", "Morphology"
    };
    
    for (int i = 0; i < cols; ++i) {
        cv::putText(mosaic, labels[i], cv::Point(i * stageWidth + 10, 30),
                   cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 0), 2);
    }
    
    cv::imwrite(outputFile, mosaic);
    std::cout << "Мозаика сохранена: " << outputFile << " (" 
              << mosaic.cols << "x" << mosaic.rows << ")\n";
}

/**
 * Тестирование на синтетическом DataMatrix.
 * Создаёт тестовое изображение и проверяет декодирование.
 * 
 * @param size Размер символа (14 для 14x14)
 * @param moduleSize Размер модуля в пикселях
 * @param addNoise Добавить шум
 * @param addHighlights Добавить блики
 * @return Успешность декодирования
 */
inline bool TestOnSynthetic(int size = 14, int moduleSize = 10,
                           bool addNoise = true, bool addHighlights = true)
{
    int imgSize = size * moduleSize;
    
    // Создаём синтетическое изображение
    cv::Mat img = cv::Mat::ones(imgSize, imgSize, CV_8UC1) * 128;
    
    // Генерируем паттерн DataMatrix
    std::srand(42);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            // L-паттерн (обязательный)
            bool isBlack = (x == 0) || (y == 0);
            
            // Случайные данные
            if (!isBlack && x > 0 && y > 0)
                isBlack = std::rand() % 2 == 0;
            
            if (isBlack) {
                cv::rectangle(img,
                             cv::Point(x * moduleSize, y * moduleSize),
                             cv::Point((x + 1) * moduleSize, (y + 1) * moduleSize),
                             cv::Scalar(0), -1);
            }
        }
    }
    
    // Добавляем шум
    if (addNoise) {
        cv::Mat noise(imgSize, imgSize, CV_8SC1);
        cv::randn(noise, 0, 20);
        img = cv::max(cv::min(img + noise, 255), 0);
    }
    
    // Добавляем блики
    if (addHighlights) {
        for (int i = 0; i < 5; ++i) {
            int x = std::rand() % imgSize;
            int y = std::rand() % imgSize;
            int radius = 5 + std::rand() % 10;
            int color = 200 + std::rand() % 55;
            cv::circle(img, cv::Point(x, y), radius, cv::Scalar(color), -1);
        }
    }
    
    // Сохраняем тестовое изображение
    cv::imwrite("synthetic_datamatrix.png", img);
    
    // Пробуем декодировать
    PreprocessingParams params;
    cv::Mat processed = PreprocessDPM(img, params);
    
    ZXing::ImageView imageView(processed.data, processed.cols, processed.rows,
                               ZXing::ImageFormat::Lum);
    auto barcodes = ZXing::ReadBarcodes(imageView);
    
    if (!barcodes.empty()) {
        std::cout << "✓ Синтетический DataMatrix декодирован: " 
                  << barcodes[0].text() << "\n";
        return true;
    } else {
        std::cout << "✗ Не удалось декодировать синтетический DataMatrix\n";
        return false;
    }
}

} // namespace DPM
