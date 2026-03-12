package com.tyazhmash.identtm.activities.scanner

import android.Manifest.permission.CAMERA
import android.Manifest.permission.READ_EXTERNAL_STORAGE
import android.Manifest.permission.WRITE_EXTERNAL_STORAGE
import android.annotation.SuppressLint
import android.content.Intent
import android.content.SharedPreferences
import android.content.pm.PackageManager.PERMISSION_GRANTED
import android.graphics.Bitmap
import android.graphics.Bitmap.CompressFormat.JPEG
import android.graphics.Color.RED
import android.hardware.camera2.CameraMetadata.FLASH_MODE_OFF
import android.hardware.camera2.CameraMetadata.FLASH_MODE_TORCH
import android.os.Bundle
import android.os.Environment.DIRECTORY_DCIM
import android.os.Environment.DIRECTORY_DOWNLOADS
import android.os.Environment.getExternalStoragePublicDirectory
import android.os.SystemClock
import android.util.Log
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import android.view.View
import android.view.View.GONE
import android.view.View.INVISIBLE
import android.view.View.VISIBLE
import android.widget.SeekBar
import androidx.appcompat.app.AppCompatActivity
import com.google.gson.Gson
import com.tyazhmash.identtm.R
import com.tyazhmash.identtm.models.scanner.ScannerResult
import com.tyazhmash.identtm.models.scanner.ScannerResultList
import com.tyazhmash.identtm.models.scanner.ScannerSettings
import com.tyazhmash.identtm.utils.AnimateViewTimerTask
import org.opencv.android.CameraBridgeViewBase.CvCameraViewFrame
import org.opencv.android.CameraBridgeViewBase.CvCameraViewListener2
import org.opencv.android.OpenCVLoader
import org.opencv.android.Utils
import org.opencv.core.Core
import org.opencv.core.Mat
import org.opencv.core.MatOfPoint
import org.opencv.core.Rect
import org.opencv.core.Scalar
import org.opencv.core.Size
import java.io.File
import java.io.FileOutputStream
import java.time.LocalDateTime
import java.util.LinkedList
import java.util.Timer
import java.util.concurrent.ConcurrentLinkedQueue
import java.util.regex.Pattern
import kotlin.concurrent.Volatile
import kotlin.math.max
import kotlin.math.min
import androidx.core.graphics.createBitmap
import androidx.core.content.edit
import com.tyazhmash.identtm.R.color.dark
import com.tyazhmash.identtm.R.color.primary
import com.tyazhmash.identtm.R.color.success
import com.tyazhmash.identtm.R.drawable.dpm_contrast_icon_black
import com.tyazhmash.identtm.R.drawable.dpm_contrast_icon_bw
import com.tyazhmash.identtm.R.drawable.dpm_contrast_icon_white
import com.tyazhmash.identtm.R.drawable.dpm_flashlight
import com.tyazhmash.identtm.R.drawable.dpm_flashlight_pressed
import com.tyazhmash.identtm.R.drawable.dpm_icon
import com.tyazhmash.identtm.R.drawable.dpm_iconizer_blur_regular_icon
import com.tyazhmash.identtm.R.drawable.dpm_iconizer_blur_regular_icon_pressed
import com.tyazhmash.identtm.R.drawable.dpm_twotone_check_circle_outline
import com.tyazhmash.identtm.R.drawable.ic_baseline_qr_code_scanner_24
import com.tyazhmash.identtm.R.string.app_name
import com.tyazhmash.identtm.databinding.ActivityScannerBinding
import com.tyazhmash.identtm.models.scanner.ScannerErrorMode.INVALIDE_CODE_OFF
import com.tyazhmash.identtm.models.scanner.ScannerErrorMode.INVALIDE_CODE_ON
import com.tyazhmash.identtm.models.scanner.ScannerMode.BARCODE_BY_BUTTON
import com.tyazhmash.identtm.models.scanner.ScannerMode.BARCODE_LIST_BY_BUTTON
import com.tyazhmash.identtm.models.scanner.ScannerMode.INSTANT_BARCODE
import com.tyazhmash.identtm.services.CameraBridge.flashMode
import com.tyazhmash.identtm.services.CameraBridge.autoContrast
import com.tyazhmash.identtm.services.CameraBridge.codeFormats
import com.tyazhmash.identtm.services.CameraBridge.codeList
import com.tyazhmash.identtm.services.CameraBridge.codePatternString
import com.tyazhmash.identtm.services.CameraBridge.isDpm
import com.tyazhmash.identtm.services.CameraBridge.isSaveFile
import com.tyazhmash.identtm.services.CameraBridge.isSavePhoto
import com.tyazhmash.identtm.services.CameraBridge.isViewLog
import com.tyazhmash.identtm.services.CameraBridge.message
import com.tyazhmash.identtm.services.CameraBridge.modeViewError
import com.tyazhmash.identtm.services.CameraBridge.rectHeight
import com.tyazhmash.identtm.services.CameraBridge.rectSizePercent
import com.tyazhmash.identtm.services.CameraBridge.rectWidth
import com.tyazhmash.identtm.services.CameraBridge.result
import com.tyazhmash.identtm.services.CameraBridge.scanMode
import com.tyazhmash.identtm.services.CameraBridge.zoom
import com.tyazhmash.identtm.utils.Tools.vibrate
import org.opencv.android.CameraBridgeViewBase.CAMERA_ID_BACK
import org.opencv.core.Core.addWeighted
import org.opencv.core.Core.convertScaleAbs
import org.opencv.core.Core.minMaxLoc
import org.opencv.core.Point
import org.opencv.imgproc.Imgproc.COLOR_RGBA2GRAY
import org.opencv.imgproc.Imgproc.GaussianBlur
import org.opencv.imgproc.Imgproc.INTER_NEAREST
import org.opencv.imgproc.Imgproc.MORPH_DILATE
import org.opencv.imgproc.Imgproc.MORPH_ERODE
import org.opencv.imgproc.Imgproc.MORPH_OPEN
import org.opencv.imgproc.Imgproc.MORPH_RECT
import org.opencv.imgproc.Imgproc.cvtColor
import org.opencv.imgproc.Imgproc.getStructuringElement
import org.opencv.imgproc.Imgproc.morphologyEx
import org.opencv.imgproc.Imgproc.polylines
import org.opencv.imgproc.Imgproc.rectangle
import org.opencv.imgproc.Imgproc.resize
import zxingcpp.BarcodeReader.Binarizer.FIXED_THRESHOLD
import zxingcpp.BarcodeReader.Binarizer.GLOBAL_HISTOGRAM
import zxingcpp.BarcodeReader.Binarizer.LOCAL_AVERAGE
import zxingcpp.BarcodeReader.Format.DATA_MATRIX
import zxingcpp.BarcodeReader.Format.NONE
import zxingcpp.BarcodeReader.Format.QR_CODE
import java.lang.Runtime.getRuntime
import java.util.concurrent.Executors.newFixedThreadPool
import kotlin.math.roundToInt

class ScannerActivity : AppCompatActivity(), CvCameraViewListener2 {
  companion object {
    val TAG = "ScannerActivity_TAG"
    val KEY_SETTINGS = "DpmSettings"
    val erodeKernels = listOf(
      0 to 3, 0 to 4, 0 to 5, 0 to 6, 0 to 7, 0 to 8, 0 to 9, 0 to 10, 0 to 11, 0 to 12,
      0 to 13, 0 to 14, 0 to 15, 0 to 16, 0 to 17, 0 to 18, 0 to 19, 0 to 20, 0 to 21, 0 to 22,
      9 to 3, 9 to 9, 10 to 4, 11 to 7, 12 to 5, 13 to 6, 14 to 4, 15 to 7, 16 to 8, 16 to 10,
      18 to 9, 19 to 10, 21 to 11, 22 to 12, 22 to 14, 22 to 18, 24 to 13, 25 to 14, 26 to 16,
      27 to 11, 27 to 15, 28 to 16, 29 to 14, 30 to 17, 31 to 18,
    )
    val dilateKernels = listOf(
      0 to 3, 0 to 4, 0 to 5, 0 to 6, 0 to 7, 0 to 8, 0 to 9, 0 to 10, 0 to 11, 0 to 12,
      0 to 13, 0 to 14, 0 to 15, 0 to 16, 0 to 17, 0 to 18, 0 to 19, 0 to 20, 0 to 21, 0 to 22,
      5 to 9, 7 to 14, 8 to 3, 9 to 4, 11 to 5, 11 to 11, 12 to 5, 12 to 6, 14 to 7, 15 to 8, 16 to 7,
      16 to 9, 18 to 10, 18 to 14, 19 to 11, 20 to 10, 21 to 12, 22 to 10, 22 to 13, 24 to 12,
      26 to 18, 28 to 17, 29 to 18, 30 to 19, 32 to 20
    )
    private val decodingExecutor = newFixedThreadPool(getRuntime().availableProcessors() - 1)
  }
  private lateinit var binding: ActivityScannerBinding
  private lateinit var preferences: SharedPreferences
  private lateinit var DIRECTORY_DCIM_APP_NAME: String
  private lateinit var DIRECTORY_DOWNLOADS_APP_NAME: String
  private lateinit var contrastRect: Rect
  private lateinit var rect: Rect
  private lateinit var frame: Mat
  private lateinit var gray: Mat
  private lateinit var crop: Mat

  // Создаём объект Блокирующей очереди для хранения промежуточных результатов
  @Volatile
  var resultQueue = ConcurrentLinkedQueue<ScannerResult?>()
  var barcodesFromQueue = LinkedList<String>()

  // Создаём объект для итогового результата
  var resultAndCorners: ScannerResult? = ScannerResult()
  var resultList = ScannerResultList()
  var remainedCodeList: LinkedList<String?>? = null
  var settings = ScannerSettings()

  // Таймер для анимации кнопки "Сканировать"
  var timer: Timer? = null
  var startIterationTime = 0L
  var cicleTime = 0L
  var startScanTime = 0L
  var camHeight = 0
  var camWidth = 0
  var paddingY = 0
  var paddingX = 0
  var isScan = false
  var isFlashLight = false
  var isPhoto = false
  var isCodeValid = true
  var isGaussian = true
  var effectMode = 2
  var currentThread = 0
  var contrastThread = 0
  var minContrast = 0.0
  var bestContrast = 0.0

  val sElement10 get() = getStructuringElement(MORPH_RECT, Size(10.0, 10.0))

  override fun onCreate(savedInstanceState: Bundle?) {
    super.onCreate(savedInstanceState)
    binding = ActivityScannerBinding.inflate(layoutInflater)
    setContentView(R.layout.activity_scanner)
    setContentView(binding.root)
    overridePendingTransition(0, 0)
    permission()
    initializeConsts()
    initializeCamera()
    initializeListeners()
    startAnimateScanButton()
    loadSettings()
  }

  override fun onResume() {
    super.onResume()
    // Инициализируем OpenCV
    OpenCVLoader.initLocal()
    binding.cameraBridgeViewBase.enableView()
    result?.let {
      if (it.isNotEmpty()) {
        resultList = it.clone()
        viewCodeList()
      } else {
        viewNullCodeList()
      }
    }
  }

  override fun onPause() {
    super.onPause()
    // Отключаем сканирование
    isScan = false
    binding.scanButton.text = "Cканировать"
    // Выключаем вывод на экран потока камеры
    binding.cameraBridgeViewBase.disableView()
    // Очищаем очередь результатов
    resultQueue.clear()
    // Сохраняем настройки в постоянную память
    saveSettings()
  }

  override fun onBackPressed() {
    // Возвращаем результат в основную активность
    returnScannedBarcodes()
    super.onBackPressed()
  }

  override fun onDestroy() {
    // Выключаем вывод на экран потока камеры
    binding.cameraBridgeViewBase.disableView()
    // Очищаем очередь результатов
    resultQueue.clear()
    // Метод onDestroy запускается при закрытии текущего экрана приложения
    super.onDestroy()
  }

  override fun onCameraViewStarted(width: Int, height: Int) {
    Log.d(TAG, "OpenCV version: " + Core.VERSION)
    Log.d(TAG, "OpenCV resolution: $width*$height")

    // Сохраняем разрешение экрана в глобальные переменные
    // (метод возвращает горизонтальное разрешение, имена не перепутаны)
    camHeight = width
    camWidth = height
    if (rectSizePercent > 0 && rectSizePercent <= 100) {
      rectWidth = (camHeight - 10) * rectSizePercent / 100
      rectHeight = (camHeight - 10) * rectSizePercent / 100
    }
    calcRect()
    // Инициализируем объекты Матриц изображений OpenCV
    frame = Mat()
    gray = Mat()
    crop = Mat()
  }

  /** Метод onCameraFrame запускается столько раз в секунду,
   * сколько кадров поступает в потоке камеры.
   * То что возвращает onCameraFrame выводится на экран */
  override fun onCameraFrame(inputFrame: CvCameraViewFrame): Mat {
    runCatching {
      // Инициализируем переменную frame(RGBA) и gray(градации серого) кадром с камеры
      frame = inputFrame.rgba()
      gray = inputFrame.gray()
      if (isDpm) doScanDpm() else doScanPaper()
      doResult()
      photoPreview()
      viewPreview()
    }.onFailure { return inputFrame.gray() }
    return frame
  }

  /** Метод onCameraViewStopped запускается при остановке потока камеры */
  override fun onCameraViewStopped() {
    // Освобождаем глобальные переменные объектов Матриц изображений для избежания утечек памяти
    frame.release()
    gray.release()
    crop.release()
  }

  fun permission() {
    // Если нет разрешений на камеру и доступ к расширенному хранилищу, запрашиваем разрешения
    if (checkSelfPermission(CAMERA) != PERMISSION_GRANTED ||
        checkSelfPermission(READ_EXTERNAL_STORAGE) != PERMISSION_GRANTED ||
        checkSelfPermission(WRITE_EXTERNAL_STORAGE) != PERMISSION_GRANTED
    ) {
      requestPermissions(
        arrayOf(CAMERA, READ_EXTERNAL_STORAGE, WRITE_EXTERNAL_STORAGE),
        101
      )
    }
  }

  override fun onRequestPermissionsResult(
    requestCode: Int, permissions: Array<String?>, grantResults: IntArray
  ) {
    super.onRequestPermissionsResult(requestCode, permissions, grantResults)
    // Если список разрешений, запрашиваем разрешения
    if (grantResults.isNotEmpty() && grantResults[0] != PERMISSION_GRANTED) permission()
  }

  @SuppressLint("ClickableViewAccessibility")
  fun initializeListeners() {
    // Создаём слушатели интерфейса
    listenScanButton()
    binding.resultButton.setOnClickListener { returnScannedBarcodes() }
    listenChangeZoom()
    listenTouch()
    listenFlashLightButton()
    listenListButton()
    if (isSavePhoto) listenPhotoButton()
    listenContrastBar()
    listenSwitchScannerButton()
    listenEffectButton()
    listenGaussian()
    if (message != null) {
      binding.messageView.text = message
    }
    // Слушатель для кнопки назад
    binding.backButton.setOnClickListener { onBackPressed() }
  }

  fun initializeConsts() {
    val appName = getString(app_name)
    val dcimDirectory = getExternalStoragePublicDirectory(DIRECTORY_DCIM)
    val downloadsDirectory = getExternalStoragePublicDirectory(DIRECTORY_DOWNLOADS)
    DIRECTORY_DCIM_APP_NAME = "${dcimDirectory}/${appName}"
    DIRECTORY_DOWNLOADS_APP_NAME = "${downloadsDirectory}/${appName}"
  }

  fun listenContrastBar() {
    // Создаём слушатель для ползунка контраста
    binding.contrastSeekBar.setOnSeekBarChangeListener(
      object : SeekBar.OnSeekBarChangeListener {
        override fun onProgressChanged(seekBar: SeekBar?, progress: Int, fromUser: Boolean) {
          // Преобразовываем контраст в необходимый порядок(0.0..3.0)
          minContrast = progress / 10.0
          autoContrast = minContrast
        }

        override fun onStartTrackingTouch(seekBar: SeekBar?) {}
        override fun onStopTrackingTouch(seekBar: SeekBar?) {}
      })
  }

  fun listenListButton() {
    binding.listButton.setOnClickListener {
      // Очищаем промежуточную переменную вывода результата
      // (иначе при возврате в активити, покажет этот одиночный результат)
      resultAndCorners = ScannerResult()
      // Очищаем очередь результатов
      resultQueue.clear()
      // Передаём прочитаные коды через DpmBridge
      result = resultList.clone()
      // Переходим в активность списка
      startActivity(Intent(this, ScannerListViewActivity::class.java))
    }
  }

  fun listenGaussian() {
    // Слушатель для кнопки переключения размытия методом Гауса
    binding.gaussianButton.setOnClickListener {
      isGaussian = !isGaussian
      updateGaussianUI()
    }
  }

  fun listenPhotoButton() {
    binding.apply {
      photoButton.visibility = VISIBLE
      // Слушатель кнопки фотографии
      photoButton.setOnClickListener {
        photoButton.visibility = INVISIBLE
        isPhoto = true
      }
    }
  }

  fun listenSwitchScannerButton() {
    // Кнопка для распознавания не DPM кодов
    binding.switchScannerButton.setOnClickListener {
      // Очищаем очередь результатов
      resultQueue.clear()
      isDpm = !isDpm
      updateSwitchScannerUI()
      updateChangeZoomUI()
      binding.cameraBridgeViewBase.setZoom()
    }
  }

  fun listenFlashLightButton() {
    binding.apply {
      // Создаём слушатель переключателя фонарика
      flashLightButton.setOnClickListener {
        // Инвертируем флаг фонарика
        isFlashLight = !isFlashLight
        updateFlashUI()
        binding.cameraBridgeViewBase.setFlashLight()
      }
    }
  }

  private fun updateFlashUI() {
    if (isFlashLight) {
      // Инициализируем FLASH_MODE значением включения вспышки
      flashMode = FLASH_MODE_TORCH
      // Устанавливаем иконку соответствующую включенному фонарику
      binding.flashLightButton.setImageResource(dpm_flashlight_pressed)
    } else {
      // Инициализируем FLASH_MODE значением выключения вспышки
      flashMode = FLASH_MODE_OFF
      // Устанавливаем иконку соответствующую выключенному фонарику
      binding.flashLightButton.setImageResource(dpm_flashlight)
    }
  }

  fun listenScanButton() {
    binding.apply {
      // Создание слушателя для кнопки "сканировать"
      scanButton.setOnClickListener {
        if (!isScan) {
          // Очищаем очередь результатов
          resultQueue.clear()
        }
        // Убираем подсказку "ущепнуть"
        runOnUiThread {
          gesturePinchView.visibility = GONE
          cardView2.visibility = GONE
        }

        // Инвертируем флаг сканирования
        isScan = !isScan

        // Надпись на кнопке соответствующая флагу
        if (isScan) {
          startScanTime = SystemClock.elapsedRealtime()
          cicleTime = SystemClock.elapsedRealtime()
          scanButton.text = "Пауза"
          barcodesFromQueue.clear()
          stopAnimateScanButton()
        } else {
          scanButton.text = "Cканировать"
          startAnimateScanButton()
        }
      }
    }
  }

  fun stopAnimateScanButton() {
    timer?.cancel()
  }

  fun startAnimateScanButton() {
    runCatching {
      timer = Timer().also {
        val task = AnimateViewTimerTask(this, binding.scanButton)
        it.schedule(task, 1000L, 1000L)
      }
    }
  }

  fun listenEffectButton() {
    // Создаём слушатель кнопки переключения распознавание чёрных и белых точек
    binding.effectButton.setOnClickListener {
      // Переключаем режим
      effectMode++
      if (effectMode > 2) effectMode = 0
      updateEffectUI()
      if (effectMode == 0) {
        // Если установлен режим "чёрных" точек, то увеличиваем контраст изображения
        minContrast = 1.5
        autoContrast = 1.5
        binding.contrastSeekBar.progress = 15
      } else {
        // Иначе контраст по умолчанию
        minContrast = 1.0
        autoContrast = 1.0
        binding.contrastSeekBar.progress = 10
      }
    }
  }

  fun listenChangeZoom() {
    // Создаём слушатель для кнопки приближения
    binding.zoomInButton.setOnClickListener {
      runCatching {
        if (zoom < 5) {
          zoom = zoom + 1
          updateChangeZoomUI()
          binding.cameraBridgeViewBase.setZoom()
        }
      }.onFailure { Log.e(TAG, it.message!!) }
    }
    // Создаём слушатель для кнопки отдаления
    binding.zoomOutButton.setOnClickListener {
      runCatching {
        if (zoom > 1) {
          zoom = zoom - 1
          updateChangeZoomUI()
          binding.cameraBridgeViewBase.setZoom()
        }
      }.onFailure { Log.e(TAG, it.message!!) }
    }
  }

  private fun updateChangeZoomUI() {
    // Выводим текующее увеличение
    binding.zoomText.text = "x${zoom.toInt()}"
  }

  @SuppressLint("ClickableViewAccessibility")
  fun listenTouch() {
    // Создаём слушатель тача на основе класса распознающего жест сжатия и расширения
    binding.cameraBridgeViewBase.setOnTouchListener(object : ScannerOnPinchListener(this) {
      override fun onDoubleTap(e: MotionEvent?) {
        // Перефокусировка
        binding.cameraBridgeViewBase.disableView()
        binding.cameraBridgeViewBase.enableView()
      }

      override fun onScale(detector: ScaleGestureDetector): Boolean {
        // Вычисляем размер области сканирования
        rectWidth = (rectWidth * detector.scaleFactor).roundToInt()
        rectWidth = max(rectWidth, 300)
        rectWidth = min(rectWidth, camHeight - 50)
        rectHeight = rectWidth

        calcRect()

        return true
      }

      override fun onTouch(v: View?, event: MotionEvent): Boolean {
        // Убираем подсказку "ущепнуть"
        runOnUiThread {
          binding.gesturePinchView.visibility = GONE
          binding.cardView2.visibility = GONE
        }
        // Проверяем есть ли двойное нажатие и запускаем настроенное действие
        if (gestureDetector.onTouchEvent(event)) return true
        // Проверяем есть ли жест расширения или сужения и запускаем настроенное действие
        if (mScaleDetector.onTouchEvent(event)) return true

        return true
      }
    })
  }

  // Инициализируем камеру
  fun initializeCamera() {
    binding.apply {
      cameraBridgeViewBase.setMaxFrameSize(3000, 1100)
      // Проверяет разрешения, если разрешения есть, то включает камеру
      cameraBridgeViewBase.setCameraPermissionGranted()
      // Выбор задней камеры
      cameraBridgeViewBase.setCameraIndex(CAMERA_ID_BACK)
      // Делаем объект камеры видимым
      cameraBridgeViewBase.visibility = VISIBLE
    }
    // Создаём слушателя потока камеры на объекте камеры
    binding.cameraBridgeViewBase.setCvCameraViewListener(this)
  }

  /** Запускаем декодирование кода с бумаги */
  fun doScanPaper() {
    // Если флаг сканирования включен
    if (isScan) {
      // Если 10 секунд нет результата, то выключаем сканирование
      if (SystemClock.elapsedRealtime() - startScanTime > 10000) {
        isScan = false
        runOnUiThread { binding.scanButton.text = "Cканировать" }
      }
      runCatching {
        resultAndCorners = null
        // Сохраняем время начала сканирования
        startIterationTime = SystemClock.elapsedRealtime()
        Mat(frame, rect).clone().let { frameCopy ->
          when (currentThread) {
            0 -> decodeZxing(frameCopy)
            1 -> decodeZxing(frameCopy, MORPH_ERODE, 0, 3)
            2 -> decodeZxing(frameCopy, MORPH_DILATE, 0, 3)
          }
          currentThread = (currentThread + 1) % 3
        }
      }.onFailure { Log.e(TAG, it.message!!) }
    }
  }

  /** Запускаем декодирование DPM кода */
  fun doScanDpm() {
    // Если флаг сканирования включен
    if (isScan) {
      // Если 30 секунд нет результата, то выключаем сканирование
      if (SystemClock.elapsedRealtime() - startScanTime > 30000) {
        isScan = false
        runOnUiThread { binding.scanButton.text = "Cканировать" }
      }
      runCatching {
        // "Обнуляем" переменную валидности баркодов(все коды валидны)
        isCodeValid = true
        // Создаём объект итогового результата
        resultAndCorners = null
        // Сохраняем время начала сканирования
        startIterationTime = SystemClock.elapsedRealtime()
        Mat(frame, rect).clone().let { frameCopy ->
          if (isGaussian) GaussianBlur(frameCopy, frameCopy, Size(3.0, 3.0), 0.0)
          if (effectMode == 0 || effectMode == 2) {
            // Чёрные точки
            val (kernel1, kernel2) = erodeKernels[currentThread % erodeKernels.size]
            decodeZxing(frameCopy, MORPH_ERODE, kernel1, kernel2)
          }
          if (effectMode == 1 || effectMode == 2) {
            // Белые точки
            val (kernel1, kernel2) = dilateKernels[currentThread % dilateKernels.size]
            decodeZxing(frameCopy, MORPH_DILATE, kernel1, kernel2)
          }
          if (currentThread == 0) {
            Log.d(TAG, "cicleTime: " + (SystemClock.elapsedRealtime() - cicleTime) / 1000.0)
            cicleTime = SystemClock.elapsedRealtime()
          }
          currentThread = (currentThread + 1) % max(erodeKernels.size, dilateKernels.size)
        }
      }.onFailure { Log.e(TAG, it.message!!) }
    }
  }

  /** Расшифровка DataMatrix кодов с помощью ZxingCpp */
  fun decodeZxing(frameCopy: Mat, effectMode: Int = -1, kernel1: Int = 0, kernel2: Int = 0) {
    decodingExecutor.submit {
      runCatching {
        var (orig, prep) = Pair(frameCopy.clone(), frameCopy.clone())
        prep = preparationEffects(prep, effectMode, kernel1, kernel2)
        (if (isDpm) rectWidth / 300..rectWidth / 100 else listOf(1)).forEach { shrink ->
          val shrink = if (shrink == 0) 1 else shrink
          val bitmap = matToBitmap(prep, shrink)
          listOf(LOCAL_AVERAGE, GLOBAL_HISTOGRAM, FIXED_THRESHOLD).forEach { binarizer ->
            ZxingCppDecoder(codeFormats, binarizer).read(bitmap)?.get(0)?.also { result ->
              val p = result.position
              val corners = MatOfPoint(
                Point(p.topLeft.x * shrink.toDouble(), p.topLeft.y * shrink.toDouble()),
                Point(p.topRight.x * shrink.toDouble(), p.topRight.y * shrink.toDouble()),
                Point(p.bottomRight.x * shrink.toDouble(), p.bottomRight.y * shrink.toDouble()),
                Point(p.bottomLeft.x * shrink.toDouble(), p.bottomLeft.y * shrink.toDouble())
              )
              polylines(crop, listOf(corners), true, Scalar(0.0, 255.0, 0.0), 6)
              result.text?.also { text ->
                ScannerResult(text, result.format, 1, corners,
                  SystemClock.elapsedRealtime() - startIterationTime,
                  shrink, effectMode, kernel1, kernel2
                ).also { it ->
                    if (resultQueue.isEmpty()) {
                      resultQueue.add(it)
                      Log.d(TAG, "zxing: ${it.barcodeValue} ${effectToStr(it.effectMode)} " +
                             "${it.kernel1} ${it.kernel2} shrink: $shrink binarizer: $binarizer")
                      if (isSaveFile) {
                        val localTime = LocalDateTime.now().toString()
                        asyncSaveImage(orig, "zxing_${localTime}_x${zoom}_orig")
                        asyncSaveImage(prep, "zxing_${localTime}_x${zoom}_prep" +
                                "_${effectToStr(it.effectMode)}_kernel_${it.kernel2}_" +
                                "size_${rectHeight}")
                      }
                    }
                  }
              }
            }
          }
        }
      }.onFailure { Log.e(TAG, it.message!!) }
    }
  }

  /** Подготовка изображения для распознавания */
  fun preparationEffects(img: Mat, effectMode: Int, kernel1: Int, kernel2: Int): Mat {
    if (effectMode == MORPH_DILATE) {
      Core.bitwise_not(img, img)
    }
    if (kernel1 >= 3) {
      morphologyEx(
        img, img, MORPH_OPEN,
        getStructuringElement(
          MORPH_RECT,
          Size(kernel1.toDouble(), kernel1.toDouble())
        )
      )
    }
    if (kernel2 >= 3) {
      morphologyEx(
        img, img, MORPH_ERODE,
        getStructuringElement(
          MORPH_RECT,
          Size(kernel2.toDouble(), kernel2.toDouble())
        )
      )
    }
    // Применяем лучший контраст изображения, но не меньше установленного на contrastSeekBar
    convertScaleAbs(img, img, getBestContrast(Mat(img, contrastRect)))
    // Конвертируем кадр OpenCV Mat в Bitmap. Методы Java принимают на вход Bitmap.
    return img
  }

  /** Получение результата */
  @Throws(ConcurrentModificationException::class)
  fun doResult() {
    // Если есть результат, то ничего не делаем
    if (resultAndCorners != null) return
    // Если очередь результатов не пуста
    if (resultQueue.isNotEmpty()) {
      isScan = false
      // Сохраняем результат из очереди результатов
      resultAndCorners = resultQueue.peek()
      // Очищаем очередь результатов
      resultQueue.clear()
      resultAndCorners?.let { resultAndCorners ->
        // Проверка штрихкода на ошибки (тройное сканирование)
        if (resultAndCorners.barcodeType != DATA_MATRIX &&
            resultAndCorners.barcodeType != QR_CODE
        ) {
          resultAndCorners.barcodeValue?.let { barcodeValue ->
            barcodesFromQueue.add(barcodeValue)
            var barcodeCount = 0
            for (barcodeFromQueue in barcodesFromQueue) {
              if (barcodeFromQueue == barcodeValue) {
                barcodeCount += 1
              }
            }
            if (barcodeCount < 3) {
              barcodesFromQueue.add(barcodeValue)
              isScan = true
              isCodeValid = false
              return
            } else {
              barcodesFromQueue.clear()
            }
          }
        }
        runCatching {
          // Проверяем валидность кода согласно полученному из DpmBridge регулярному выражению
          isCodeValid = Pattern
            .compile(codePatternString)
            .matcher(resultAndCorners.barcodeValue ?: "")
            .find()
        }.onFailure { Log.e(TAG, it.message!!) }
        if (isCodeValid) {
          vibrate(this, 100)
          when (scanMode) {
            BARCODE_BY_BUTTON      -> viewOneCode()
            INSTANT_BARCODE        -> returnScannedBarcodes()
            BARCODE_LIST_BY_BUTTON -> {
              resultList.add(resultAndCorners)
              viewCodeList()
              codeList?.apply {
                // Сразу возвращаем баркод в запустившую активность (режим немедленного возврата кода)
                if (isNotEmpty() && remainedCodeList!!.isEmpty()) returnScannedBarcodes()
              }
            }
          }
        } else {
          // Если выбран режим скрытия ошибок, то продолжаем сканирование
          if (scanMode != BARCODE_BY_BUTTON || modeViewError == INVALIDE_CODE_OFF) {
            isScan = true
            return
          }
          vibrate(this, 100)
          viewInvalidCode()
        }
        runOnUiThread {
          // В потоке интерфейса
          binding.scanButton.text = "Cканировать"
          // Выводим время нахождения кода и параметры успешного распознавания
          if (isViewLog) {
            binding.workTimeText.text = "${resultAndCorners.workTime} ms " +
                                        "${effectToStr(resultAndCorners.effectMode)} " +
                                        "${resultAndCorners.kernel1} ${resultAndCorners.kernel2}"
          }
        }
      }
    } else {
      binding.apply {
        runOnUiThread {
          // Иначе скрываем кнопку результата
          if (scanMode != BARCODE_LIST_BY_BUTTON) {
            resultButton.visibility = INVISIBLE
            resultButton.text = ""
          }
          if (isViewLog) workTimeText.text = ""
        }
      }
    }
  }

  /** Метод отображения не валидных баркодов и сопутствующей информации */
  fun viewInvalidCode() {
    binding.apply {
      runOnUiThread {
        resultButton.visibility = VISIBLE
        resultButton.setIconResource(R.drawable.dpm_twotone_block)
        resultButton.setIconTintResource(R.color.danger)
        resultButton.setTextColor(RED)
        // Отображаем результат + ОШИБКА
        resultAndCorners?.barcodeValue?.apply {
          resultButton.text = substring(0, min(50, length))
        }
      }
    }
  }

  fun viewNullCodeList() {
    binding.apply {
      if (scanMode == BARCODE_LIST_BY_BUTTON) {
        codeList?.let { codeList ->
          // Если от запустившей активности пришёл список кодов
          if (codeList.isNotEmpty()) {
            runOnUiThread {
              resultButton.text = "Прочитано: \n0(0) из " + codeList.size
            }
          } else {
            runOnUiThread {
              resultButton.text = "Прочитано: 0"
            }
          }
        }
        // Убираем с экрана предыдущие результаты
        runOnUiThread {
          // Установка иконки и цвета
          resultButton.setIconResource(dpm_icon)
          resultButton.setIconTintResource(primary)
          // Скрываем кнопки результата и списка баркодов
          listButton.visibility = VISIBLE
          resultButton.visibility = VISIBLE
          // Цвет шрифта чёрный
          resultButton.setTextColor(getColor(dark))
        }
      }
    }
  }

  /** Метод отображения одного кода на экране */
  fun viewOneCode() {
    binding.apply {
      // Если текущий результат не пуст, то отображаем одиночный код на экране
      resultAndCorners?.apply {
        barcodeValue?.apply {
          if (isNotEmpty()) {
            runOnUiThread {
              // Цвет шрифта чёрный
              resultButton.setTextColor(getColor(dark))
              resultButton.setIconResource(dpm_twotone_check_circle_outline)
              resultButton.setIconTintResource(success)
              // Отображаем результат
              resultButton.text = substring(0, min(50, length))
              resultButton.visibility = VISIBLE
              listButton.visibility = INVISIBLE
            }
          }
        }
      }
    }
  }

  /** Метод отображения списка кодов на экране */
  fun viewCodeList() {
    binding.apply {
      // Если выбран режим сканирования списка кодов
      if (scanMode == BARCODE_LIST_BY_BUTTON && resultList.isNotEmpty()) {
        // Достаём последний баркод из списка и обрезаем его до 50 символов
        val resultString = resultList[resultList.size - 1].barcodeValue!!.substring(
          0, min(50, resultList[resultList.size - 1].barcodeValue!!.length)
        )

        if (codeList == null) {
          runOnUiThread {
            // Иначе только количество прочитаных кодов и последний код
            resultButton.text = "Прочитано: ${resultList.size}\n$resultString"
          }
        } else {
          // Если от запустившей активности пришёл список кодов
          codeList?.let { codeList ->
            if (codeList.isNotEmpty()) {
              // Создаём списки для отображение текущего прогресса чтения кодов
              resultList.barcodeStringList.also { stringResultList ->
                codeList.barcodeStringList.also { remainedCodeList ->
                  stringResultList.indices.forEach { i ->
                    for (j in remainedCodeList.indices) {
                      if (stringResultList[i] == remainedCodeList[j]) {
                        // Удаляем баркодв из спика оставшихся баркодов
                        remainedCodeList.removeAt(j)
                        break
                      }
                    }
                  }
                  // Количество прочитаных кодов, которые были во входящем списке
                  val recognizedCount = codeList.size - remainedCodeList.size
                  runOnUiThread {
                    // Выводим информацию о прочитаных кодах и последний код
                    resultButton.text = "Прочитано: \n$recognizedCount(${resultList.size}) из " +
                                        "${codeList.size}\n$resultString"
                  }
                }
              }
            }
          }
        }
        runOnUiThread {
          resultButton.setTextColor(getColor(dark))
          resultButton.setIconResource(dpm_icon)
          resultButton.setIconTintResource(primary)
          listButton.visibility = VISIBLE
          resultButton.visibility = VISIBLE
        }
      }
    }
  }

  /** Выводим информацию и эффекты поверх превью камеры */
  fun viewPreview() {
    runCatching {
      // Ограничиваем crop до зоны сканирования
      crop = Mat(frame, rect)
      // Накладываем на crop эффект поверх кадра превью
      if (isDpm && effectMode != 2) {
        val effectResult = Mat()
        morphologyEx(crop, effectResult, effectMode, sElement10)
        addWeighted(crop, 0.5, effectResult, 0.5, 0.0, crop)
        effectResult.release()
      }
      // Пропуск 31 кадра, для снижения нагрузки
      contrastThread = (contrastThread + 1) % 32
      if (contrastThread == 0) {
        // Получаем множитель наилучшего контраста исходя из разности максимум-минимум
        bestContrast = getBestContrast(Mat(crop, contrastRect))
        // Плавно меняем контраст на превью до лучшего
        if (bestContrast > autoContrast + 0.4)
          autoContrast += 0.5
        else if (bestContrast < autoContrast - 0.4)
          autoContrast -= 0.5
        // Отображение автоконтраста на SeekBar
        runOnUiThread {
          binding.autoSeekBar.progress = (autoContrast * 10).toInt()
        }
      }
      // Применяем выбранный контраст на превью области сканирования
      convertScaleAbs(crop, crop, autoContrast)
      // Рисуем границы области сканирования
      rectangle(frame, rect, Scalar(255.0, 0.0, 0.0), 6)
      // Рисуем четырёх угольник с координатами углов возвращёнными в результате
      resultAndCorners?.apply {
        if (corner4 == null) return
        if (isCodeValid || modeViewError == INVALIDE_CODE_ON) {
          val corners = listOf(MatOfPoint(corner1, corner2, corner3, corner4))
          polylines(crop, corners, true, Scalar(0.0, 255.0, 0.0), 6)
        }
      }
    }.onFailure {
      frame = gray
      Log.e(TAG, "Ошибка превью!\n${it.message}")
    }
  }

  /** Проверяем нужно ли делать фотографию, если нужно, то делаем */
  fun photoPreview() {
    // Если нажата кнопка фото
    if (isPhoto) {
      runCatching {
        // Делаем фото оригинала превью
        saveImage(
          Mat(frame.clone(), rect),
          "dpm_${LocalDateTime.now()}_x${zoom}_preview_orig_crop"
        )
        saveImage(
          frame.clone(),
          "dpm_${LocalDateTime.now()}_x${zoom}_preview_orig"
        )
        // Запускаем вибрацию длинной 100 мс
        vibrate(this, 100)
      }.onFailure {
        frame = gray
        Log.e(TAG, it.message!!)
      }
      // Выключаем флаг фото
      isPhoto = false
      // Возвращаем кнопку фото
      runOnUiThread {
        binding.photoButton.visibility = VISIBLE
      }
    }
  }

  fun getBestContrast(crop: Mat): Double {
    Mat().let { contrastCrop ->
      try {
        var colorRange: Double
        var maxRange = 0.0
        var resultContrast = minContrast
        var i = minContrast
        while (i <= 3.0) {
          convertScaleAbs(crop, contrastCrop, i)
          cvtColor(contrastCrop, contrastCrop, COLOR_RGBA2GRAY)
          val minMaxLocResult = minMaxLoc(contrastCrop)
          val max = minMaxLocResult.maxVal
          val min = minMaxLocResult.minVal
          colorRange = max - min
          if (maxRange < colorRange) {
            maxRange = colorRange
            resultContrast = i
          }
          i += 0.5
        }
        return resultContrast
      } finally {
        contrastCrop.release()
      }
    }
  }

  @Throws(NullPointerException::class, ConcurrentModificationException::class)
  fun matToBitmap(image: Mat, shrink: Int): Bitmap {
    val prep = image.clone()
    val height = image.height() / shrink
    val width = image.width() / shrink
    if (shrink > 1) {
      resize(prep, prep, Size(width.toDouble(), height.toDouble()), INTER_NEAREST.toDouble())
    }
    val bitmap = createBitmap(width, height, Bitmap.Config.ARGB_8888)
    runCatching { Utils.matToBitmap(prep, bitmap) }
    prep.release()
    return bitmap
  }

  fun effectToStr(effect: Int): String {
    return when (effect) {
      MORPH_ERODE  -> "erode"
      MORPH_DILATE -> "dilate"
      else         -> "NONE"
    }
  }

  // Метод передающий результат в переменную result синглтона DpmBridge
  fun returnScannedBarcodes() {
    if (resultList.isNotEmpty()) isScan = false
    else
      resultAndCorners?.let { resultAndCorners ->
        isScan = false
        if (scanMode != BARCODE_LIST_BY_BUTTON) {
          resultList.add(resultAndCorners)
        }
        result = resultList.clone()
        resultList.clear()
        runOnUiThread {
          binding.resultButton.visibility = INVISIBLE
          binding.listButton.visibility = INVISIBLE
        }
        this.finish()
      }
  }

  fun getEffectText(effectMode: Int): String {
    return when (effectMode) {
      0    -> "чёрные точки"
      1    -> "белые точки"
      3    -> "специальный режим"
      else -> "чёрные и белые точки"
    }
  }

  fun loadSettings() {
    runCatching {
      // Создаём объект для сохранения настроек в долговременную память
      preferences = getSharedPreferences(KEY_SETTINGS, MODE_PRIVATE)
      // Загружаем настройки в json из постоянного хранилища
      val json = preferences.getString(KEY_SETTINGS, "")
      if (!json.isNullOrEmpty()) {
        settings = Gson().fromJson(json, ScannerSettings::class.java)
        effectMode = settings.effectMode
        isFlashLight = settings.isFlashLight
        rectHeight = settings.rectHeight
        rectWidth = settings.rectWidth
      }
      calcRect()
      updateUI()
    }.onFailure {
      Log.e(TAG, "Ошибка при загрузке настроек", it)
    }
  }

  private fun updateUI() {
    // Видимость кнопки переключения режима сканера (бумага или метал)
    if (codeFormats.contains(NONE) || codeFormats.contains(DATA_MATRIX)) {
      binding.switchScannerButton.visibility = VISIBLE
    } else {
      binding.switchScannerButton.visibility = INVISIBLE
      isDpm = false
    }
    updateFlashUI()
    updateGaussianUI()
    updateSwitchScannerUI()
    updateEffectUI()
    updateChangeZoomUI()
    updateContrastUI()
  }

  private fun updateEffectUI() {
    binding.effectButton.setImageResource(getEffectIcon(effectMode))
    binding.effectText.text = getEffectText(effectMode)
  }

  private fun updateContrastUI() {
    // Минимальный контраст исходя из режима превью
    minContrast = if (effectMode == 0) 1.6 else 1.0
    // Устанавливаем текущий контраст на SeekBar
    binding.contrastSeekBar.progress = (minContrast * 10).toInt()
  }

  private fun updateGaussianUI() {
    if (isGaussian) {
      binding.gaussianButton.setImageResource(dpm_iconizer_blur_regular_icon_pressed)
    } else {
      binding.gaussianButton.setImageResource(dpm_iconizer_blur_regular_icon)
    }
  }

  private fun updateSwitchScannerUI() {
    if (isDpm) {
      zoom = 2f
      binding.effectButton.visibility = VISIBLE
      binding.gaussianButton.visibility = VISIBLE
      binding.appNameText.text = "С МЕТАЛЛА"
      binding.switchScannerButton.text = " С БУМАГИ "
      binding.scanButton.setIconResource(dpm_icon)
      binding.switchScannerButton.setIconResource(ic_baseline_qr_code_scanner_24)
    } else {
      effectMode = 2
      binding.effectButton.visibility = INVISIBLE
      binding.gaussianButton.visibility = INVISIBLE
      binding.appNameText.text = "С БУМАГИ"
      binding.switchScannerButton.text = "С МЕТАЛЛА"
      binding.scanButton.setIconResource(ic_baseline_qr_code_scanner_24)
      binding.switchScannerButton.setIconResource(dpm_icon)
    }
  }

  fun getEffectIcon(effectMode: Int): Int {
    return when (effectMode) {
      0    -> dpm_contrast_icon_black
      1    -> dpm_contrast_icon_white
      else -> dpm_contrast_icon_bw
    }
  }

  fun saveSettings() {
    runCatching {
      // Сохраняем текущие настройки в объект класса настроект
      settings.effectMode = effectMode
      settings.isFlashLight = isFlashLight
      // Сохраняем размер области сканирования, если она не пришла из веба
      if (rectSizePercent == 0) {
        settings.rectHeight = rectHeight
        settings.rectWidth = rectWidth
      }
      // Серилизация объекта настроек в json
      val json = Gson().toJson(settings)
      // Сохранение настроек в постоянную память
      preferences.edit { putString(KEY_SETTINGS, json) }
    }.onFailure { Log.e(TAG, "Ошибка при сохранении настроек", it) }
  }

  /** Пересчитывает область сканирования */
  fun calcRect() {
    runCatching {
      rectHeight = rectWidth
      // Отступы области сканирования от края экрана
      paddingY = max(0, camHeight / 2 - rectHeight / 2)
      paddingX = max(0, camWidth / 2 - rectWidth / 2)
      // Ограничиваем отступы, чтобы прямоугольник не вышел за пределы экрана
      paddingY = min(camHeight - rectHeight, paddingY)
      paddingX = min(camWidth - rectWidth, paddingX)
      // Прямоугольник области сканирования
      rect = Rect(
        Point(paddingY.toDouble(), paddingX.toDouble()),
        Point(rectHeight + paddingY.toDouble(), rectWidth + paddingX.toDouble())
      )
      // Прямоугольник области определения контраста (1/2 от области сканирования)
      contrastRect = Rect(
        Point(rectHeight / 2.0 - rectHeight / 4.0, rectHeight / 2.0 - rectHeight / 4.0),
        Point(rectHeight / 2.0 + rectHeight / 4.0, rectHeight / 2.0 + rectHeight / 4.0)
      )
    }.onFailure { Log.e(TAG, it.message!!) }
  }

  // Метод для сохранения исходного кадра и обработанного кадра отсканированного изображения в jpg
  fun saveImage(img: Mat, outputFileName: String): String? {
    runCatching {
      // Создаём директорию, если её не существует
      File(DIRECTORY_DCIM_APP_NAME).apply { if (!exists()) mkdir() }
      // Создаём объект File с названием сохраняемого файла и путём к нему
      val file = File(
        DIRECTORY_DCIM_APP_NAME,
        "${outputFileName.replace(":", "_")}.jpg"
      )
      // Создаём исходящий поток данных в файл
      FileOutputStream(file).use {
        // Конвертируем в JPG(качество 100%) и направляем в исходящий поток
        matToBitmap(img, 1).compress(JPEG, 100, it)
      }
      return file.absolutePath
    }.onFailure { Log.e(TAG, it.message!!) }
    return null
  }

  fun asyncSaveImage(img: Mat, outputFileName: String) {
    decodingExecutor.submit { saveImage(img.clone(), outputFileName) }
  }
}
