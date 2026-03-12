package com.tyazhmash.identtm.activities.scanner

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.provider.DocumentsContract
import android.provider.DocumentsContract.Document.COLUMN_DISPLAY_NAME
import android.util.Log
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import androidx.core.net.toUri
import com.google.gson.Gson
import com.tyazhmash.identtm.R.drawable.dpm_baseline_history
import com.tyazhmash.identtm.activities.scanner.SMat.Companion.sequenceToString
import com.tyazhmash.identtm.activities.scanner.SMat.Effect.Companion.CLOSE
import com.tyazhmash.identtm.activities.scanner.SMat.Effect.Companion.CONTRAST
import com.tyazhmash.identtm.activities.scanner.SMat.Effect.Companion.DILATE
import com.tyazhmash.identtm.activities.scanner.SMat.Effect.Companion.ERODE
import com.tyazhmash.identtm.activities.scanner.SMat.Effect.Companion.GRADIENT
import com.tyazhmash.identtm.activities.scanner.SMat.Effect.Companion.NONE
import com.tyazhmash.identtm.activities.scanner.SMat.Effect.Companion.OPEN
import com.tyazhmash.identtm.activities.scanner.SMat.Step
import com.tyazhmash.identtm.databinding.ActivityDataSetBinding
import com.tyazhmash.identtm.services.CameraBridge.codeFormats
import org.opencv.android.OpenCVLoader
import org.opencv.core.Mat
import org.opencv.core.MatOfByte
import org.opencv.core.Point
import org.opencv.core.Scalar
import org.opencv.imgcodecs.Imgcodecs
import org.opencv.imgcodecs.Imgcodecs.IMREAD_UNCHANGED
import org.opencv.imgcodecs.Imgcodecs.imdecode
import org.opencv.imgproc.Imgproc.circle
import zxingcpp.BarcodeReader
import zxingcpp.BarcodeReader.Binarizer.FIXED_THRESHOLD
import zxingcpp.BarcodeReader.Binarizer.GLOBAL_HISTOGRAM
import zxingcpp.BarcodeReader.Binarizer.LOCAL_AVERAGE
import java.io.ByteArrayOutputStream
import java.io.InputStream

class DataSet : AppCompatActivity() {
  private lateinit var binding: ActivityDataSetBinding
  val TAG = "TAG"
  private var treeUri: Uri? = null
  private var imageUris: List<String> = emptyList()
  private var resultsList = mutableListOf<Array<Any?>>()
  private var currentIndex = 0
  private var isProcessing = false

  override fun onCreate(savedInstanceState: Bundle?) {
    super.onCreate(savedInstanceState)
    binding = ActivityDataSetBinding.inflate(layoutInflater)
    setContentView(binding.root)
    binding.stopButton.setOnClickListener {
      isProcessing = false
    }
    openDocumentTreeLauncher.launch(null)
  }

  override fun onResume() {
    super.onResume()
    OpenCVLoader.initLocal()
  }

  private val openDocumentTreeLauncher =
    registerForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
      uri?.let {
        this.treeUri = it
        // Запрашиваем права на управление файлами в выбранной директории
        val takeFlags =
          Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION
        contentResolver.takePersistableUriPermission(it, takeFlags)

        // Получаем список файлов из директории
        imageUris = getListOfImageUris(it)
        currentIndex = 0
        isProcessing = true
        nextFrame()
      }
    }

  private fun nextFrame() {
    if (!isProcessing || currentIndex >= imageUris.size) {
      val json = Gson().toJson(resultsList)
      saveResultsToFile(json)
      Log.d(TAG, "процесс остановлен")
      // Возвращаем исходную иконку
      runOnUiThread { binding.imageView.setImageResource(dpm_baseline_history) }
      return
    }

    val currentUri = imageUris[currentIndex]

    Thread {
      runCatching {
        val inputStream = contentResolver.openInputStream(currentUri.toUri())
        if (inputStream != null) {
          val mat = SMat(inputStreamToMat(inputStream))
          inputStream.close()

          val clone = mat.clone()

          Log.d(TAG, "$currentIndex - " + "${currentUri.toUri().path?.split('/')?.last()}")

          var ratio = 1.0
          val targetSize = 500.0
          if (clone.width() > targetSize || clone.height() > targetSize) {
            var width = clone.width().toDouble()
            var height = clone.height().toDouble()
            if (width < height) {
              ratio = width / targetSize
              width = targetSize
              height = height / ratio
            } else if (width > height) {
              ratio = height / targetSize
              height = targetSize
              width = width / ratio
            } else {
              width = targetSize
              height = targetSize
            }
            clone.resize(width, height).clone()
          }

          clone.gaussian(3)

          label1@
          for(e1 in listOf(NONE, OPEN, CLOSE)) {
            for(e2 in listOf(ERODE, DILATE, GRADIENT)) {
              label2@
              for(k1 in (if (e1 == NONE) mutableListOf(0) else (3..22))) {
                if (e1 == CONTRAST && k1 < 10) continue
                for(k2 in 3..22) {
                  if (!isProcessing) break@label1
                  if (e1 != e2) {
                    decodeZxing(
                      clone, mutableListOf(Step(e1, k1), Step(e2, k2)), ratio, currentUri
                    ).let {
                      if (it) break@label1
                    }
                  }
                }
              }
            }
          }
        } else {
          Log.e(TAG, "Не удалось открыть InputStream для: $currentUri")
        }
      }.onFailure {
        Log.e(TAG, "Ошибка при обработке изображения: ${it.message}", it)
      }

      // Показываем следующее изображение
      currentIndex++
      nextFrame()
    }.start()
  }

  /** Расшифровка DataMatrix кодов с помощью ZxingCpp */
  fun decodeZxing(mat: SMat, sequence: List<Step>, ratio: Double, currentUri: String): Boolean {
    val prep = mat.clone().sequence(sequence)
    (1..10).forEach { shrink ->
      val bitmap = prep.clone().shrink(shrink).toBitmap()
      runOnUiThread { binding.imageView.setImageBitmap(bitmap) }
      listOf(LOCAL_AVERAGE, GLOBAL_HISTOGRAM, FIXED_THRESHOLD).forEach { binarizer ->
        ZxingCppDecoder(codeFormats, binarizer).read(bitmap)?.get(0)?.also { result ->
          result.text?.also { text ->
            var topLeft = result.position.topLeft
            var topRight = result.position.topRight
            var bottomRight = result.position.bottomRight
            var bottomLeft = result.position.bottomLeft
            // Создаём копию prep для рисования (чтобы не изменять оригинал, который используется в других итерациях)
            val prepWithPoints = prep.clone()
            // Рисуем точки на prepWithPoints
            drawThickGreenPointsOnMat(prepWithPoints, topLeft, topRight, bottomRight, bottomLeft, shrink)
            runOnUiThread {
              binding.resultText.text =
                "$currentIndex ${currentUri.toUri().path?.split('/')?.last()} $text \n${sequenceToString(sequence)}"
            }
            Log.d(TAG, "$text w${mat.width()} h${mat.height()} ${sequenceToString(sequence)} shrink $shrink binarizer $binarizer")
            topLeft = android.graphics.Point((topLeft.x * shrink * ratio).toInt(), (topLeft.y * shrink * ratio).toInt())
            topRight = android.graphics.Point((topRight.x * shrink * ratio).toInt(), (topRight.y * shrink * ratio).toInt())
            bottomRight = android.graphics.Point((bottomRight.x * shrink * ratio).toInt(), (bottomRight.y * shrink * ratio).toInt())
            bottomLeft = android.graphics.Point((bottomLeft.x * shrink * ratio).toInt(), (bottomLeft.y * shrink * ratio).toInt())
            val fixRatioResult = BarcodeReader.Result(
              result.format, result.bytes, result.text, result.contentType, BarcodeReader.Position(
                topLeft, topRight, bottomRight, bottomLeft, result.position.orientation
              ), result.orientation, result.ecLevel, result.symbologyIdentifier, result.sequenceSize,
              result.sequenceIndex, result.sequenceId, result.readerInit, result.lineCount, result.error
            )
            resultsList.add(arrayOf(
              currentUri.toUri().path?.split('/')?.last(),
              fixRatioResult,
              "w${mat.width()} h${mat.height()} ${
                sequenceToString(sequence)
              } shrink $shrink binarizer $binarizer"
            ))
            // Сохраняем подготовленное изображение с нарисованными точками
            saveMatToSameDirectory(
              prepWithPoints, currentUri,
              "_w${mat.width()}_h${mat.height()}_res_eff_${sequenceToString(sequence)}" +
              "shr_${shrink}_bin_${binarizer}_txt_${text}_" +
              "[(${topLeft.x},${topLeft.y})," +
              "(${topRight.x},${topRight.y})," +
              "(${bottomRight.x},${bottomRight.y})," +
              "(${bottomLeft.x},${bottomLeft.y})]"
            )
            prepWithPoints.release()
            return true
          }
        }
      }
    }
    return false
  }

  private fun saveResultsToFile(jsonString: String) {
    val currentTreeUri = this.treeUri
    if (currentTreeUri == null) {
      Log.e(TAG, "treeUri не установлен, невозможно сохранить результаты")
      return
    }

    try {
      // Получаем URI корневой директории дерева (где находятся файлы)
      val directoryUri = DocumentsContract.buildChildDocumentsUriUsingTree(
        currentTreeUri,
        DocumentsContract.getTreeDocumentId(currentTreeUri)
      )

      // Имя файла для результатов
      val resultsFileName = "results.json"

      // Создаём файл в этой директории
      val resultsFileUri = DocumentsContract.createDocument(
        contentResolver,
        directoryUri,
        "application/json", // MIME-тип для JSON
        resultsFileName
      )

      if (resultsFileUri != null) {
        // Открываем поток вывода для созданного файла
        contentResolver.openOutputStream(resultsFileUri).use { outputStream ->
          if (outputStream != null) {
            // Записываем JSON-строку в файл как UTF-8
            outputStream.write(jsonString.toByteArray(Charsets.UTF_8))
            Log.d(TAG, "Результаты сохранены в: $resultsFileUri")
          } else {
            Log.e(TAG, "Не удалось открыть OutputStream для файла результатов: $resultsFileUri")
          }
        }
      } else {
        Log.e(TAG, "Не удалось создать файл результатов: $resultsFileName")
      }
    } catch (e: Exception) {
      Log.e(TAG, "Ошибка при сохранении результатов в файл: ${e.message}", e)
    }
  }

  // Обновим функцию сохранения, чтобы использовать сохранённый treeUri
  /** Сохраняет Mat изображение в тот же каталог, что и исходный файл, с постфиксом */
  private fun saveMatToSameDirectory(prep: Mat, currentUri: String, postfix: String) {
    val currentTreeUri = this.treeUri // <-- Используем сохранённый treeUri
    if (currentTreeUri == null) {
      Log.e(TAG, "treeUri не установлен, невозможно сохранить файл")
      return
    }

    try {
      // Получаем URI корневой директории дерева (где находятся файлы)
      val directoryUri = DocumentsContract.buildChildDocumentsUriUsingTree(
        currentTreeUri,
        DocumentsContract.getTreeDocumentId(currentTreeUri)
      )

      // Получаем имя исходного файла из URI
      val originalFileName = getFileNameFromUri(currentUri.toUri())
      if (originalFileName == null) {
        Log.e(TAG, "Не удалось извлечь имя файла из URI: $currentUri")
        return
      }

      // Формируем новое имя файла, добавляя очищенный постфикс перед расширением
      val newNameWithPostfix = addPostfixToFileName(originalFileName, postfix)

      // Создаём файл в этой директории
      val newFileUri = DocumentsContract.createDocument(
        contentResolver,
        directoryUri, // <-- URI директории из сохранённого treeUri
        "image/jpeg",
        newNameWithPostfix
      )

      if (newFileUri != null) {
        val matOfBytes = MatOfByte()
        Imgcodecs.imencode(".jpg", prep, matOfBytes)
        contentResolver.openOutputStream(newFileUri)?.use { outputStream ->
          outputStream.write(matOfBytes.toArray())
        }
//        Log.d(TAG, "Изображение сохранено: $newFileUri")
      } else {
        Log.e(TAG, "Не удалось создать файл: $newNameWithPostfix")
      }
    } catch (e: Exception) {
      Log.e(TAG, "Ошибка при сохранении Mat в файл: ${e.message}", e)
    }
  }

  // Вспомогательная функция для извлечения имени файла из URI
  private fun getFileNameFromUri(uri: Uri): String? {
    return try {
      contentResolver.query(uri, arrayOf(COLUMN_DISPLAY_NAME), null, null, null)?.use { cursor ->
        if (cursor.moveToFirst()) {
          cursor.getString(0)
        } else {
          null
        }
      }
    } catch (e: Exception) {
      Log.e(TAG, "Ошибка при получении имени файла из URI: ${e.message}", e)
      null
    }
  }

  // Вспомогательная функция для добавления постфикса к имени файла перед расширением
  private fun addPostfixToFileName(fileName: String, postfix: String): String {
    // Очищаем постфикс от недопустимых символов для имён файлов в Android/Linux
    // Заменяем на подчёркивание или удаляем
    val cleanedPostfix = postfix.map { char ->
      when (char) {
        '<', '>', ':', '"', '|', '?', '*', '/', '\\' -> '_' // Заменяем на _
        ' ' -> '_' // Заменяем пробелы на _
        else -> char
      }
    }.joinToString(separator = "")

    val lastDotIndex = fileName.lastIndexOf('.')
    return if (lastDotIndex > 0) {
      fileName.substring(0, lastDotIndex) + cleanedPostfix + fileName.substring(lastDotIndex)
    } else {
      // Если нет расширения, просто добавляем постфикс в конец
      fileName + cleanedPostfix
    }
  }

  // Функция для удаления файла через URI
  private fun deleteFileWithUri(fileUri: String): Boolean {
    return try {
      DocumentsContract.deleteDocument(contentResolver, fileUri.toUri())
      true
    } catch (e: Exception) {
      Log.e(TAG, "Ошибка при удалении файла: ${e.message}", e)
      false
    }
  }

  private fun getListOfImageUris(treeUri: Uri): List<String> {
    val imageUris = mutableListOf<String>()
    try {
      val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(
        treeUri,
        DocumentsContract.getTreeDocumentId(treeUri)
      )
      contentResolver.query(
        childrenUri, arrayOf(
          DocumentsContract.Document.COLUMN_DOCUMENT_ID,
          COLUMN_DISPLAY_NAME
        ), null, null, null
      )?.use { cursor ->
        while (cursor.moveToNext()) {
          val docId = cursor.getString(0)
          val displayName = cursor.getString(1)
          if (isImageFile(displayName)) {
            val documentUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, docId)
            imageUris.add(documentUri.toString())
          }
        }
      }
    } catch (e: Exception) {
      Log.e(TAG, "Ошибка при чтении содержимого каталога: ${e.message}", e)
    }
    return imageUris
  }

  private fun isImageFile(fileName: String): Boolean {
    val lowerFileName = fileName.lowercase()
    return lowerFileName.endsWith(".jpg") || lowerFileName.endsWith(
      ".jpeg"
    ) || lowerFileName.endsWith(".png") || lowerFileName.endsWith(".bmp")
  }

  // Вспомогательная функция для конвертации InputStream в Mat
  private fun inputStreamToMat(inputStream: InputStream): Mat {
    val buffer = ByteArrayOutputStream()
    val data = ByteArray(1024)
    var bytesRead: Int
    while (inputStream.read(data, 0, data.size).also { bytesRead = it } != -1) {
      buffer.write(data, 0, bytesRead)
    }
    val imageData = buffer.toByteArray()
    return imdecode(MatOfByte(*imageData), IMREAD_UNCHANGED)
  }

  private fun drawThickGreenPointsOnMat(mat: Mat, topLeft: android.graphics.Point, topRight: android.graphics.Point, bottomRight: android.graphics.Point, bottomLeft: android.graphics.Point, shrink: Int) {
    val scale = shrink.toDouble()
    val thickness = 3 // Толщина точки (в пикселях на оригинальном изображении, перед увеличением)
    val radius = 1 // Радиус точки (в пикселях на оригинальном изображении, перед увеличением)
    // Цвет BGR: Green -> Scalar(0, 255, 0)
    val greenColor = Scalar(0.0, 255.0, 0.0)
    // Рисуем точки, умножая координаты на shrink
    circle(mat, Point(topLeft.x.toDouble() * scale, topLeft.y.toDouble() * scale), radius, greenColor, thickness)
    circle(mat, Point(topRight.x.toDouble() * scale, topRight.y.toDouble() * scale), radius, greenColor, thickness)
    circle(mat, Point(bottomRight.x.toDouble() * scale, bottomRight.y.toDouble() * scale), radius, greenColor, thickness)
    circle(mat, Point(bottomLeft.x.toDouble() * scale, bottomLeft.y.toDouble() * scale), radius, greenColor, thickness)
  }
}