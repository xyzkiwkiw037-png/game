package com.toystory3.nativeport;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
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
    private String baseStatus = "";
    private TextView overlayStatus;
    private Button btnPickFolder;
    private File internalUsrdir;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        internalUsrdir = new File(getFilesDir(), "USRDIR");
        if (!internalUsrdir.exists()) {
            internalUsrdir.mkdirs();
        }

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

        LinearLayout uiLayer = new LinearLayout(this);
        uiLayer.setOrientation(LinearLayout.VERTICAL);
        uiLayer.setPadding(24, 24, 24, 24);

        overlayStatus = new TextView(this);
        overlayStatus.setTextColor(Color.WHITE);
        overlayStatus.setTextSize(12f);

        btnPickFolder = new Button(this);
        btnPickFolder.setText("Pilih Folder Game (USRDIR)");
        btnPickFolder.setOnClickListener(v -> openFolderPicker());

        LinearLayout.LayoutParams btnParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        btnParams.topMargin = 16;

        uiLayer.addView(overlayStatus);
        uiLayer.addView(btnPickFolder, btnParams);

        root.addView(glView);
        root.addView(uiLayer);
        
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

        refreshEngineState();
    }

    private void openFolderPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, REQ_PICK_FOLDER);
    }

    private void refreshEngineState() {
        if (new File(internalUsrdir, "Init.tsc").exists()) {
            baseStatus = startEngine(internalUsrdir.getAbsolutePath());
            overlayStatus.setText(baseStatus + "\nInput Aktif: NONE");
            btnPickFolder.setText("Ganti Folder Game");
        } else {
            baseStatus = "Data game belum dimuat.\nKetuk tombol di bawah lalu pilih folder USRDIR (atau folder ekstrakan ISO).";
            overlayStatus.setText(baseStatus);
            btnPickFolder.setVisibility(View.VISIBLE);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_FOLDER && resultCode == RESULT_OK && data != null && data.getData() != null) {
            Uri treeUri = data.getData();
            getContentResolver().takePersistableUriPermission(treeUri, Intent.FLAG_GRANT_READ_URI_PERMISSION);

            overlayStatus.setText("Mencari & menyalin file game dari File Manager...");
            btnPickFolder.setEnabled(false);

            new Thread(() -> {
                String rootDocId = DocumentsContract.getTreeDocumentId(treeUri);
                String usrdirDocId = findUsrdirDocId(treeUri, rootDocId, 0);
                if (usrdirDocId != null) {
                    copyDirectoryFromTree(treeUri, usrdirDocId, internalUsrdir);
                }
                runOnUiThread(() -> {
                    btnPickFolder.setEnabled(true);
                    refreshEngineState();
                });
            }).start();
        }
    }

    // Mencari folder yang berisi Init.tsc secara rekursif hingga kedalaman 3 tingkat
    private String findUsrdirDocId(Uri treeUri, String currentDocId, int depth) {
        if (depth > 3) return null;
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, currentDocId);
        java.util.List<String> subDirs = new java.util.ArrayList<>();

        try (Cursor c = getContentResolver().query(childrenUri, new String[]{
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE
        }, null, null, null)) {
            if (c != null) {
                while (c.moveToNext()) {
                    String docId = c.getString(0);
                    String name = c.getString(1);
                    String mime = c.getString(2);
                    if ("Init.tsc".equalsIgnoreCase(name)) {
                        return currentDocId;
                    }
                    if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                        subDirs.add(docId);
                    }
                }
            }
        } catch (Exception ignored) {}

        for (String subId : subDirs) {
            String found = findUsrdirDocId(treeUri, subId, depth + 1);
            if (found != null) return found;
        }
        return null;
    }

    private void copyDirectoryFromTree(Uri treeUri, String docId, File destDir) {
        if (!destDir.exists()) destDir.mkdirs();
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, docId);
        try (Cursor c = getContentResolver().query(childrenUri, new String[]{
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE
        }, null, null, null)) {
            if (c == null) return;
            while (c.moveToNext()) {
                String childId = c.getString(0);
                String name = c.getString(1);
                String mime = c.getString(2);
                File target = new File(destDir, name);

                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                    // Lewati folder video/musik besar saat tes awal agar penyalinan cepat
                    if ("Music".equalsIgnoreCase(name) || "Movies".equalsIgnoreCase(name)) continue;
                    copyDirectoryFromTree(treeUri, childId, target);
                } else {
                    Uri fileUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, childId);
                    try (InputStream in = getContentResolver().openInputStream(fileUri);
                         OutputStream out = new FileOutputStream(target)) {
                        if (in != null) {
                            byte[] buf = new byte[16384];
                            int len;
                            while ((len = in.read(buf)) > 0) {
                                out.write(buf, 0, len);
                            }
                        }
                    } catch (Exception ignored) {}
                }
            }
        } catch (Exception ignored) {}
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        boolean down = (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_MOVE);
        String active = onTouchInput(event.getX(), event.getY(), down);
        if (overlayStatus != null && new File(internalUsrdir, "Init.tsc").exists()) {
            overlayStatus.setText(baseStatus + "\nInput Aktif: " + active);
        }
        return true;
    }

    public native String startEngine(String usrdirPath);
    public native String onTouchInput(float x, float y, boolean down);
    public native void onSurfaceCreated();
    public native void onSurfaceChanged(int width, int height);
    public native void onDrawFrame();
    public native void startNewGameNative(int charMode);
}
