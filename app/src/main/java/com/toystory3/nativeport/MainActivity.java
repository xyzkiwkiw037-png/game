package com.toystory3.nativeport;

import android.os.Bundle;
import android.os.Environment;
import android.widget.TextView;
import androidx.appcompat.app.AppCompatActivity;

public class MainActivity extends AppCompatActivity {
    static {
        System.loadLibrary("ts3native");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        TextView tv = new TextView(this);
        tv.setPadding(40, 40, 40, 40);
        tv.setTextSize(16f);
        setContentView(tv);

        String usrdirPath = Environment.getExternalStorageDirectory().getAbsolutePath()
                + "/ToyStory3_Extracted/PSP_GAME/USRDIR";

        String result = startEngine(usrdirPath);
        tv.setText("Status Engine Native:\n\n" + result + "\n\nPath dicari:\n" + usrdirPath);
    }

    public native String startEngine(String usrdirPath);
}
