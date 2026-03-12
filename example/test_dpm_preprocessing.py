# Тестовый скрипт для проверки DPM-предобработки
# Требует наличия тестовых изображений

import cv2
import numpy as np
import sys

def test_preprocessing():
    """
    Тест функций предобработки на синтетическом изображении
    """
    print("Тестирование DPM предобработки...")
    
    # Создаём синтетическое изображение DataMatrix 14x14
    size = 14
    module_size = 10  # пикселей на модуль
    img_size = size * module_size
    
    # Базовое изображение (серый металл)
    img = np.ones((img_size, img_size), dtype=np.uint8) * 128
    
    # Генерируем случайный DataMatrix паттерн
    np.random.seed(42)
    pattern = np.random.randint(0, 2, (size, size), dtype=np.uint8)
    
    # Рисуем L-паттерн (обязательный для DataMatrix)
    pattern[:, 0] = 1  # Левая граница
    pattern[0, :] = 1  # Нижняя граница (в DataMatrix это L-паттерн)
    
    # Рисуем модули
    for y in range(size):
        for x in range(size):
            if pattern[y, x] == 1:
                cv2.rectangle(img, 
                             (x * module_size, y * module_size),
                             ((x + 1) * module_size, (y + 1) * module_size),
                             0, -1)
    
    # Добавляем шум (текстура металла)
    noise = np.random.normal(0, 20, img.shape).astype(np.int16)
    img = np.clip(img.astype(np.int16) + noise, 0, 255).astype(np.uint8)
    
    # Добавляем блики
    num_highlights = 5
    for _ in range(num_highlights):
        x = np.random.randint(0, img_size)
        y = np.random.randint(0, img_size)
        radius = np.random.randint(5, 15)
        color = np.random.randint(200, 255)
        cv2.circle(img, (x, y), radius, int(color), -1)
    
    # Сохраняем тестовое изображение
    cv2.imwrite("test_dpm_input.png", img)
    print("✓ Создано тестовое изображение: test_dpm_input.png")
    
    # Тестируем предобработку
    from DPMPreprocessing import PreprocessDPM, PreprocessingParams
    
    params = PreprocessingParams()
    params.enabled = True
    params.morphKernelSize = 3
    params.adaptiveThresholdBlockSize = 15
    params.highlightThreshold = 200
    
    result = PreprocessDPM(img, params)
    cv2.imwrite("test_dpm_output.png", result)
    print("✓ Результат предобработки: test_dpm_output.png")
    
    print("\nТест завершён успешно!")
    return True

if __name__ == "__main__":
    test_preprocessing()
