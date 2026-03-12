package com.tyazhmash.identtm.activities.scanner;

import android.content.Context;
import android.view.GestureDetector;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;
import android.view.View;

public class ScannerOnPinchListener extends View implements View.OnTouchListener, ScaleGestureDetector.OnScaleGestureListener {
   ScaleGestureDetector mScaleDetector =
      new ScaleGestureDetector(getContext(), this);
   GestureDetector gestureDetector;

   public ScannerOnPinchListener(Context context) {
      super(context);
      gestureDetector = new GestureDetector(context, new GestureListener());
   }

   @Override
   public boolean onTouch(View v, MotionEvent event) {
      if (mScaleDetector.onTouchEvent(event))
         return true;
      if (gestureDetector.onTouchEvent(event))
         return true;
      return super.onTouchEvent(event);
   }

   @Override
   public boolean onScale(ScaleGestureDetector detector) {
      // Code for scale here
      return true;
   }

   @Override
   public boolean onScaleBegin(ScaleGestureDetector detector) {
      // Code for scale begin here
      return true;
   }

   @Override
   public void onScaleEnd(ScaleGestureDetector detector) {
      // Code for scale end here
   }

   private final class GestureListener extends GestureDetector.SimpleOnGestureListener {

      @Override
      public boolean onDown(MotionEvent e) {
         return true;
      }

      @Override
      public boolean onDoubleTap(MotionEvent e) {
         ScannerOnPinchListener.this.onDoubleTap(e);
         return super.onDoubleTap(e);
      }
   }

   public void onDoubleTap(MotionEvent e) {
      // To be overridden when implementing listener
   }
}
