package com.toystory3.nativeport;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import androidx.documentfile.provider.DocumentFile;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class MainActivity extends Activity {
    static {
        System.loadLibrary("ts3native");
    }

    private static final int REQ_PICK_FOLDER = 1001;
    private TextView statusText;
    private Button btnPickFolder;
    private File internalUsrdir;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        internalUsrdir = new File(getFilesDir(), "USRDIR");

        FrameLayout root = new FrameLayout(this);

        GLSurfaceView glView = new GLSurfaceView(this);
        glView.setEGLContextClientVersion(3);
        glView.setRenderer(new GLSurfaceView.Renderer() {
            @Override
            public void onSurfaceCreated(GL10 gl, EGLConfig config) {
                MainActivity.this.onSurfaceCreated();
            }

            @Override
            public void onSurfaceChanged(GL10 gl, int w, int h) {
                MainActivity.this.onSurfaceChanged(w, h);
            }

            @Override
            public void onDrawFrame(GL10 gl) {
                MainActivity.this.onDrawFrame();
            }
        });

        glView.setOnTouchListener((v, event) -> {
            int action = event.getActionMasked();
            boolean down = (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_MOVE);
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                down = false;
            }
            String hudState = onTouchInput(event.getX(), event.getY(), down);
            if (statusText != null) {
                statusText.setText(hudState);
            }
            return true;
        });
        root.addView(glView);

        // Panel Status & Tombol Folder di Kiri Atas
        LinearLayout uiLayer = new LinearLayout(this);
        uiLayer.setOrientation(LinearLayout.VERTICAL);
        uiLayer.setPadding(24, 24, 24, 24);

        statusText = new TextView(this);
        statusText.setTextColor(Color.WHITE);
        statusText.setTextSize(12f);

        btnPickFolder = new Button(this);
        btnPickFolder.setText("Pilih Folder PSP_GAME / USRDIR");
        btnPickFolder.setOnClickListener(v -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivityForResult(intent, REQ_PICK_FOLDER);
        });

        uiLayer.addView(statusText);
        uiLayer.addView(btnPickFolder);
        root.addView(uiLayer);

        // Menu Utama NEW GAME di Tengah Layar
        LinearLayout menuBox = new LinearLayout(this);
        menuBox.setOrientation(LinearLayout.VERTICAL);
        menuBox.setGravity(Gravity.CENTER);

        Button btnBuzz = new Button(this);
        btnBuzz.setText("NEW GAME - BUZZ LIGHTYEAR");
        btnBuzz.setTextSize(16f);

        Button btnWoody = new Button(this);
        btnWoody.setText("NEW GAME - SHERIFF WOODY");
        btnWoody.setTextSize(16f);

        btnBuzz.setOnClickListener(v -> {
            startNewGameNative(0);
            menuBox.setVisibility(View.GONE);
            btnPickFolder.setVisibility(View.GONE);
        });

        btnWoody.setOnClickListener(v -> {
            startNewGameNative(1);
            menuBox.setVisibility(View.GONE);
            btnPickFolder.setVisibility(View.GONE);
        });

        menuBox.addView(btnBuzz);
        menuBox.addView(btnWoody);
        root.addView(menuBox, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.CENTER));

        setContentView(root);

        if (hasValidGameFiles(internalUsrdir)) {
            statusText.setText(startEngine(internalUsrdir.getAbsolutePath()));
            btnPickFolder.setText("Ganti Folder Game");
        } else {
            statusText.setText("Pilih folder USRDIR atau ketuk NEW GAME untuk langsung masuk Kamar Andy");
        }
    }

    private boolean hasValidGameFiles(File dir) {
        return new File(dir, "Init.tsc").exists() || new File(dir, "DATAS/BUZZST.DPP").exists();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_FOLDER && resultCode == RESULT_OK && data != null && data.getData() != null) {
            Uri treeUri = data.getData();
            statusText.setText("Menyalin aset USRDIR ke penyimpanan internal...");
            btnPickFolder.setEnabled(false);

            new Thread(() -> {
                DocumentFile picked = DocumentFile.fromTreeUri(this, treeUri);
                DocumentFile usrdirDoc = findUsrdir(picked);
                if (usrdirDoc != null) {
                    copyDirectory(usrdirDoc, internalUsrdir);
                }
                runOnUiThread(() -> {
                    btnPickFolder.setEnabled(true);
                    if (hasValidGameFiles(internalUsrdir)) {
                        statusText.setText(startEngine(internalUsrdir.getAbsolutePath()));
                        btnPickFolder.setText("Ganti Folder Game");
                    } else {
                        statusText.setText("Folder USRDIR tidak ditemukan di lokasi tersebut.");
                    }
                });
            }).start();
        }
    }

    private DocumentFile findUsrdir(DocumentFile root) {
        if (root == null) return null;
        if ("USRDIR".equalsIgnoreCase(root.getName())) return root;
        for (DocumentFile f : root.listFiles()) {
            if (f.isDirectory()) {
                if ("USRDIR".equalsIgnoreCase(f.getName())) return f;
                if ("PSP_GAME".equalsIgnoreCase(f.getName())) {
                    DocumentFile sub = f.findFile("USRDIR");
                    if (sub != null) return sub;
                }
            }
        }
        return root;
    }

    private void copyDirectory(DocumentFile src, File dst) {
        if (!dst.exists()) dst.mkdirs();
        for (DocumentFile f : src.listFiles()) {
            if (f.getName() == null) continue;
            File out = new File(dst, f.getName());
            if (f.isDirectory()) {
                copyDirectory(f, out);
            } else {
                try (InputStream in = getContentResolver().openInputStream(f.getUri());
                     OutputStream os = new FileOutputStream(out)) {
                    byte[] buf = new byte[32768];
                    int len;
                    while ((len = in.read(buf)) > 0) os.write(buf, 0, len);
                } catch (Exception ignored) {}
            }
        }
    }

    public native String startEngine(String usrdirPath);
    public native void startNewGameNative(int charMode);
    public native String onTouchInput(float x, float y, boolean down);
    public native void onSurfaceCreated();
    public native void onSurfaceChanged(int width, int height);
    public native void onDrawFrame();
}
