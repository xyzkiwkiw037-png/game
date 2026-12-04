package com.toystory3.nativeport;

import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.os.Environment;
import android.widget.FrameLayout;
import android.widget.TextView;
import android.graphics.Color;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;
import androidx.appcompat.app.AppCompatActivity;

public class MainActivity extends AppCompatActivity {
    static {
        System.loadLibrary("ts3native");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        String usrdirPath = Environment.getExternalStorageDirectory().getAbsolutePath()
                + "/ToyStory3_Extracted/PSP_GAME/USRDIR";
        String status = startEngine(usrdirPath);

        FrameLayout root = new FrameLayout(this);

        GLSurfaceView glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(3);
        glView.setRenderer(new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                MainActivity.this.onSurfaceCreated();
            }
            @Override
            public void onSurfaceChanged(GL10 gl, int width, int height) {
                MainActivity.this.onSurfaceChanged(width, height);
            }
            @Override
            public void onDrawFrame(GL10 gl) {
                MainActivity.this.onDrawFrame();
            }
        });

        TextView overlayStatus = new TextView(this);
        overlayStatus.setText(status);
        overlayStatus.setTextColor(Color.WHITE);
        overlayStatus.setPadding(24, 24, 24, 24);

        root.addView(glView);
        root.addView(overlayStatus);
        setContentView(root);
    }

    public native String startEngine(String usrdirPath);
    public native void onSurfaceCreated();
    public native void onSurfaceChanged(int width, int height);
    public native void onDrawFrame();
}
