/*
 * Тестовый пример для DPM предобработки
 * 
 * Создаёт синтетическое изображение DataMatrix 14x14
 * с шумом и бликами, затем пытается декодировать.
 * 
 * Использование:
 *   ZXingDPMDemo.exe [output_image.png]
 */

#include "DPMPreprocessing.h"
#include "ZXingOpenCV.h"

#include <opencv2/opencv.hpp>
#include <iostream>
#include <cstdlib>
#include <ctime>

using namespace cv;
using namespace std;

/**
 * Создание синтетического DataMatrix 14x14
 */
cv::Mat createSyntheticDataMatrix(int size = 14, int moduleSize = 15)
{
    int imgSize = size * moduleSize;
    
    // Создаём серое изображение (имитация металла)
    cv::Mat img(imgSize, imgSize, CV_8UC1, Scalar(128));
    
    // Генерируем случайный паттерн
    std::srand(42); // Фиксированный seed для воспроизводимости
    std::vector<std::vector<bool>> pattern(size, std::vector<bool>(size));
    
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            // L-паттерн (обязательный для DataMatrix)
            if (x == 0 || y == 0) {
                pattern[y][x] = true;
            } else {
                // Случайные данные для внутренних модулей
                pattern[y][x] = (std::rand() % 2) == 1;
            }
        }
    }
    
    // Рисуем модули
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            if (pattern[y][x]) {
                cv::rectangle(img,
                             cv::Point(x * moduleSize, y * moduleSize),
                             cv::Point((x + 1) * moduleSize - 1, (y + 1) * moduleSize - 1),
                             Scalar(0), -1);
            }
        }
    }
    
    return img;
}

/**
 * Добавление шума (текстура металла)
 */
void addNoise(cv::Mat& img, int mean = 0, int stddev = 20)
{
    cv::Mat noise(img.size(), CV_8SC1);
    cv::randn(noise, mean, stddev);
    
    cv::Mat result;
    cv::add(img, noise, result, cv::noArray(), CV_8UC1);
    img = result;
}

/**
 * Добавление бликов
 */
void addHighlights(cv::Mat& img, int count = 5)
{
    for (int i = 0; i < count; ++i) {
        int x = std::rand() % img.cols;
        int y = std::rand() % img.rows;
        int radius = 5 + std::rand() % 10;
        int color = 200 + std::rand() % 55;
        
        cv::circle(img, cv::Point(x, y), radius, Scalar(color), -1);
    }
}

/**
 * Основная функция
 */
int main(int argc, char** argv)
{
    std::string outputFile = "synthetic_datamatrix.png";
    if (argc > 1)
        outputFile = argv[1];
    
    std::cout << "=== DPM DataMatrix Demo ===\n\n";
    
    // Шаг 1: Создание синтетического изображения
    std::cout << "1. Создание синтетического DataMatrix 14x14...\n";
    cv::Mat baseImage = createSyntheticDataMatrix(14, 15);
    std::cout << "   Размер: " << baseImage.cols << "x" << baseImage.rows << "\n";
    
    // Шаг 2: Добавление шума
    std::cout << "2. Добавление шума (текстура металла)...\n";
    addNoise(baseImage, 0, 20);
    
    // Шаг 3: Добавление бликов
    std::cout << "3. Добавление бликов...\n";
    addHighlights(baseImage, 5);
    
    // Сохранение исходного изображения
    cv::imwrite(outputFile, baseImage);
    std::cout << "   Сохранено: " << outputFile << "\n\n";
    
    // Шаг 4: Предобработка
    std::cout << "4. Предобработка (DPM)...\n";
    DPM::PreprocessingParams params;
    params.morphKernelSize = 3;
    params.adaptiveThresholdBlockSize = 15;
    params.highlightThreshold = 200;
    params.morphOperation = 1; // Close
    params.bilateralFilterSigma = 50.0;
    
    cv::Mat processed = DPM::PreprocessDPM(baseImage, params);
    cv::imwrite("synthetic_processed.png", processed);
    std::cout << "   Сохранено: synthetic_processed.png\n\n";
    
    // Шаг 5: Визуализация этапов
    std::cout << "5. Визуализация этапов предобработки...\n";
    cv::Mat stages = DPM::VisualizePreprocessingStages(baseImage, params);
    cv::imwrite("synthetic_stages.png", stages);
    std::cout << "   Сохранено: synthetic_stages.png\n\n";
    
    // Шаг 6: Декодирование
    std::cout << "6. Декодирование ZXing...\n";
    
    ZXing::ImageView imageView(processed.data, processed.cols, processed.rows,
                               ZXing::ImageFormat::Lum);
    
    ZXing::ReaderOptions options;
    options.setFormats(ZXing::BarcodeFormat::DataMatrix);
    options.setTryHarder(true);

    auto barcodes = ZXing::ReadBarcodes(imageView, options);

    if (!barcodes.empty()) {
        std::cout << "   ✓ УСПЕХ!\n";
        std::cout << "   Текст: " << barcodes[0].text() << "\n";
        std::cout << "   Формат: " << ToString(barcodes[0].format()) << "\n";
        std::cout << "   Размер: " << barcodes[0].bytes().size() << " байт\n";
        auto version = barcodes[0].extra(ZXing::BarcodeExtra::Version);
        if (!version.empty())
            std::cout << "   Версия: " << version << "\n";
    } else {
        std::cout << "   ✗ НЕ УДАЛОСЬ\n";
        std::cout << "   Попробуйте изменить параметры предобработки\n";
    }
    
    std::cout << "\n=== Завершено ===\n";
    std::cout << "\nСозданные файлы:\n";
    std::cout << "  - " << outputFile << " (исходное с шумом и бликами)\n";
    std::cout << "  - synthetic_processed.png (после предобработки)\n";
    std::cout << "  - synthetic_stages.png (6 этапов предобработки)\n";
    
    // Отображение результатов
    std::cout << "\nНажмите любую клавишу для просмотра результатов...\n";
    
    cv::namedWindow("Original", WINDOW_NORMAL);
    cv::namedWindow("Processed", WINDOW_NORMAL);
    cv::namedWindow("Stages", WINDOW_NORMAL);
    
    cv::imshow("Original", baseImage);
    cv::imshow("Processed", processed);
    cv::imshow("Stages", stages);
    
    cv::waitKey(0);
    
    return 0;
}
