package com.toystory3.nativeport;

import android.graphics.Color;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.os.Environment;
import android.view.MotionEvent;
import android.widget.FrameLayout;
import android.widget.TextView;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;
import androidx.appcompat.app.AppCompatActivity;

public class MainActivity extends AppCompatActivity {
    static {
        System.loadLibrary("ts3native");
    }

    private String baseStatus = "";
    private TextView overlayStatus;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        String usrdirPath = Environment.getExternalStorageDirectory().getAbsolutePath()
                + "/ToyStory3_Extracted/PSP_GAME/USRDIR";
        baseStatus = startEngine(usrdirPath);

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

        overlayStatus = new TextView(this);
        overlayStatus.setText(baseStatus + "\nInput Aktif: NONE");
        overlayStatus.setTextColor(Color.WHITE);
        overlayStatus.setTextSize(13f);
        overlayStatus.setPadding(24, 24, 24, 24);

        root.addView(glView);
        root.addView(overlayStatus);
        setContentView(root);
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        boolean down = (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_MOVE);
        String active = onTouchInput(event.getX(), event.getY(), down);
        if (overlayStatus != null) {
            overlayStatus.setText(baseStatus + "\nInput Aktif: " + active);
        }
        return true;
    }

    public native String startEngine(String usrdirPath);
    public native String onTouchInput(float x, float y, boolean down);
    public native void onSurfaceCreated();
    public native void onSurfaceChanged(int width, int height);
    public native void onDrawFrame();
}
