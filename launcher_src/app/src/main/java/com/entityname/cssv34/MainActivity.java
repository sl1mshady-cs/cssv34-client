package com.entityname.cssv34;

import android.Manifest;
import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.util.Log;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.TextView;

import com.epicgames.mobile.eossdk.EOSSDK;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

public class MainActivity extends Activity {
    static {
        System.loadLibrary("SDL2");
        System.loadLibrary("launcher");
        System.loadLibrary("EOSSDK");
    }

    private static final int REQ_RUNTIME_PERMISSIONS = 100;

    private boolean mGameStarted = false;
    private boolean mWaitingExternalStorageSettings = false;
    private boolean mRuntimeDialogShown = false;

    public static native int setenv(String name, String value, int overwrite);
    public static native void setArgs(String args);

    public static String getDefaultDir() {
        File dir = Environment.getExternalStorageDirectory();
        Log.v("cssv34", "Dir:" + dir);
        if (dir == null || !dir.exists()) {
            return "/sdcard/";
        }
        return dir.getPath();
    }

    public static void initNatives(Context context, Intent intent) {
        ExtractAssets.extractVPK(context);
        ExtractAssets.extractFonts(context);
        String vpks = context.getFilesDir().getPath() + "/" + ExtractAssets.VPK_NAME;

        ApplicationInfo appinf = context.getApplicationInfo();
        String gamepath = getDefaultDir() + "/srceng";

        String argv = "";
        Log.v("CSSV34", gamepath);

        setenv("LANG", Locale.getDefault().toString(), 1);
        setenv("APP_DATA_PATH", appinf.dataDir, 1);
        setenv("APP_LIB_PATH", appinf.nativeLibraryDir, 1);
        setenv("EXTRAS_VPK_PATH", vpks, 1);
        setenv("VALVE_GAME_PATH", gamepath, 1);

        setArgs(argv);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        EOSSDK.init(this);
        super.onCreate(savedInstanceState);
        requestWindowFeature(1);
        setContentView(R.layout.activity_main);

        TextView view = findViewById(R.id.textView);
        if (view != null) {
            view.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    mWaitingExternalStorageSettings = false;
                    mRuntimeDialogShown = false;
                    checkAndRequestPermissions();
                }
            });
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (!mGameStarted) {
            checkAndRequestPermissions();
        }
    }

    private void checkAndRequestPermissions() {
        if (mGameStarted) {
            return;
        }

        if (Build.VERSION.SDK_INT >= 30 && !Environment.isExternalStorageManager()) {
            setStatusText("Нужен доступ ко всем файлам — выдайте разрешение и вернитесь в приложение");
            if (!mWaitingExternalStorageSettings) {
                mWaitingExternalStorageSettings = true;
                try {
                    Intent i = new Intent(
                            Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                            Uri.parse("package:" + getPackageName())
                    );
                    startActivity(i);
                } catch (Exception e) {
                    Intent i = new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION);
                    startActivity(i);
                }
            }
            return;
        }
        mWaitingExternalStorageSettings = false;

        if (Build.VERSION.SDK_INT >= 23) {
            List<String> missing = new ArrayList<>();

            if (checkSelfPermission(Manifest.permission.RECORD_AUDIO)
                    != PackageManager.PERMISSION_GRANTED) {
                missing.add(Manifest.permission.RECORD_AUDIO);
            }

            if (Build.VERSION.SDK_INT < 30) {
                if (checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE)
                        != PackageManager.PERMISSION_GRANTED) {
                    missing.add(Manifest.permission.READ_EXTERNAL_STORAGE);
                }
                if (checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE)
                        != PackageManager.PERMISSION_GRANTED) {
                    missing.add(Manifest.permission.WRITE_EXTERNAL_STORAGE);
                }
            }

            if (!missing.isEmpty()) {
                setStatusText("Ожидание разрешений (память и микрофон)...");
                if (!mRuntimeDialogShown) {
                    mRuntimeDialogShown = true;
                    requestPermissions(
                            missing.toArray(new String[0]),
                            REQ_RUNTIME_PERMISSIONS
                    );
                }
                return;
            }
        }

        startSource();
    }

    @Override
    public void onRequestPermissionsResult(
            int requestCode,
            String[] permissions,
            int[] grantResults
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);

        if (requestCode != REQ_RUNTIME_PERMISSIONS) {
            return;
        }

        boolean allGranted = grantResults.length > 0;
        for (int result : grantResults) {
            if (result != PackageManager.PERMISSION_GRANTED) {
                allGranted = false;
                break;
            }
        }

        if (allGranted) {
            mRuntimeDialogShown = false;
            checkAndRequestPermissions();
        } else {
            boolean permanentlyDenied = false;
            if (Build.VERSION.SDK_INT >= 23) {
                for (String perm : permissions) {
                    if (checkSelfPermission(perm) != PackageManager.PERMISSION_GRANTED
                            && !shouldShowRequestPermissionRationale(perm)) {
                        permanentlyDenied = true;
                        break;
                    }
                }
            }

            if (permanentlyDenied) {
                setStatusText("Разрешения отклонены. Откройте настройки приложения и выдайте доступ к микрофону и файлам");
                Intent intent = new Intent(
                        Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                        Uri.parse("package:" + getPackageName())
                );
                startActivity(intent);
            } else {
                setStatusText("Не все разрешения выданы. Нажмите на экран, чтобы запросить снова");
            }
        }
    }

    private void setStatusText(String text) {
        TextView view = findViewById(R.id.textView);
        if (view != null) {
            view.setText(text);
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            hideSystemUi();
        }
    }

    public void startSource() {
        if (mGameStarted) {
            return;
        }
        mGameStarted = true;

        Intent intent = new Intent(MainActivity.this, SDLActivity.class);
        startActivity(intent);
        finish();
    }

    private void hideSystemUi() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController insetsController = getWindow().getInsetsController();
            if (insetsController != null) {
                insetsController.hide(WindowInsets.Type.systemBars());
                insetsController.setSystemBarsBehavior(
                        WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                );
            }
        }
    }
}
