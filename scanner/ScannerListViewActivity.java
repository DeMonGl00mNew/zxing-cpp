package com.tyazhmash.identtm.activities.scanner;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;

import android.graphics.Color;
import android.os.Bundle;
import android.util.SparseBooleanArray;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.ListAdapter;
import android.widget.ListView;
import android.widget.TextView;

import java.util.LinkedList;

import com.tyazhmash.identtm.R;
import com.tyazhmash.identtm.models.scanner.*;
import com.tyazhmash.identtm.services.*;

public class ScannerListViewActivity extends AppCompatActivity {
   protected LinkedList<String> list, remainedCodeList1, remainedCodeList2;
   ScannerResultList result;
   protected ListView listView;
   protected TextView remainedView;

   @Override
   protected void onCreate(Bundle savedInstanceState) {
      super.onCreate(savedInstanceState);
      setContentView(R.layout.activity_scanner_list_view);

      // получаем экземплы элементов
      listView = findViewById(R.id.list_view);
      remainedView = findViewById(R.id.remainedView);

      // определяем строковый список
      list = CameraBridge.result.getBarcodeStringList();

      // Определяем тему списка, в зависимости от прав пользователя(с выбором или нет)
      int listTheme = android.R.layout.simple_list_item_1;
      if (CameraBridge.isViewLog) {
         listTheme = android.R.layout.simple_list_item_multiple_choice;
      }

      // адаптер данных для списка
      ArrayAdapter<String> adapter;
      if (CameraBridge.codeList != null && CameraBridge.codeList.size() > 0) {
         // промежуточные списки для расчтёта оставшихся баркодов
         remainedCodeList1 = CameraBridge.codeList.getBarcodeStringList();
         remainedCodeList2 = CameraBridge.codeList.getBarcodeStringList();
         // инициализация расширенного адаптера
         adapter = new ArrayAdapter<>(this, listTheme, list) {
            @NonNull
            @Override
            public View getView(int position, @Nullable View convertView, @NonNull ViewGroup parent) {
               // Приводим к TextView для доступа к дополнтельным свойствам(в частности цвет текста)
               TextView view = (TextView) super.getView(position, convertView, parent);
               // Меняем цвет текста всех элементов на серый
               view.setTextColor(getColor(R.color.medium));
               for (int i = 0; i < remainedCodeList1.size(); i++) {
                  // Если элемент есть в списке оставшихся
                  if (getItem(position).equals(remainedCodeList1.get(i))) {
                     // меняем цвет текста на чёрный
                     view.setTextColor(Color.BLACK);
                     // удаляем элемент из списка оставшихся
                     remainedCodeList1.remove(i);
                     // выходим из цикла для перехода к следующему элементу входящего списка
                     break;
                  }
               }
               return view;
            }
         };

         // Устанавливаем адаптер
         listView.setAdapter(adapter);
         // Фикс прокрутки списка
         setListViewHeightBasedOnChildren(listView);

         for (int i = 0; i < list.size(); i++) {
            for (int j = 0; j < remainedCodeList2.size(); j++) {
               // Если элемент есть в списке оставшихся
               if (list.get(i).equals(remainedCodeList2.get(j))) {
                  // ставим ему маркер выбора
                  listView.setItemChecked(i, true);
                  // удаляем элемент из списка оставшихся
                  remainedCodeList2.remove(j);
                  break;
               }
            }
         }

         // Если размер списка оставшихся элементов больше нуля
         if (remainedCodeList2.size() > 0) {
            runOnUiThread(() -> {
               // Выводим красным цветом сообщение о количестве прочитаных кодов
               remainedView.setTextColor(getColor(R.color.danger));
               remainedView.setText(
                  "Прочитано: " + (
                    CameraBridge.codeList.size() - remainedCodeList2.size()) + " из " + CameraBridge.codeList.size()
                     + "\n\n" + String.join("\n\n", remainedCodeList2)
               );
               remainedView.setVisibility(View.VISIBLE);
            });
         } else {
            runOnUiThread(() -> {
               // Или зелёным цветом все из всех
               remainedView.setTextColor(getColor(R.color.success));
               remainedView.setText(
                  "Прочитано: " + CameraBridge.codeList.size() + " из " + CameraBridge.codeList.size()
               );
               remainedView.setVisibility(View.VISIBLE);
            });
         }
      } else {
         // Иначе инициализируем простой адаптер
         adapter = new ArrayAdapter<>(this, listTheme, list);

         // Устанавливаем адаптер
         listView.setAdapter(adapter);
         // Фикс прокрутки списка
         setListViewHeightBasedOnChildren(listView);

         // Выбираем маркерами все элементы списка
         for (int i = 0; i < list.size(); i++) {
            listView.setItemChecked(i, true);
         }
      }

      // Создаём слушатель для кнопки назад
      findViewById(R.id.backButton).setOnClickListener(v -> onBackPressed());
   }

   protected void returnBarcodes() {
      result = new ScannerResultList();
      // Булевый массив отмеченных позиций списка
      SparseBooleanArray selected = listView.getCheckedItemPositions();
      // Добавляем в результирующй список выбранные позиции
      for (int i = 0; i < CameraBridge.result.size(); i++) {
         if (selected.get(i)) {
            result.add(CameraBridge.result.get(i));
         }
      }

      // Возвращаем обновлённый список через DpmBridge.result
      CameraBridge.result = result.clone();
   }

   // Фикс прокрутки списка
   public static void setListViewHeightBasedOnChildren(ListView listView) {
      ListAdapter listAdapter = listView.getAdapter();
      if (listAdapter == null) return;

      int desiredWidth = View.MeasureSpec.makeMeasureSpec(listView.getWidth(),
         View.MeasureSpec.UNSPECIFIED);
      int totalHeight = 0;
      View view = null;
      for (int i = 0; i < listAdapter.getCount(); i++) {
         view = listAdapter.getView(i, view, listView);
         if (i == 0) view.setLayoutParams(new
            ViewGroup.LayoutParams(desiredWidth,
            ViewGroup.LayoutParams.WRAP_CONTENT));

         view.measure(desiredWidth, View.MeasureSpec.UNSPECIFIED);
         totalHeight += view.getMeasuredHeight() * 1.5;
      }

      ViewGroup.LayoutParams params = listView.getLayoutParams();

      params.height = totalHeight + (listView.getDividerHeight() * listAdapter.getCount());

      listView.setLayoutParams(params);
      listView.requestLayout();
   }

   @Override
   public void onBackPressed() {
      // Если у пользователя достаточно прав запускаем метод возврата результата
      if (CameraBridge.isViewLog) {
         returnBarcodes();
      }
      super.onBackPressed();
   }
}
