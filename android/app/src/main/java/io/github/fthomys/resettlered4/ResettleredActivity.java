package io.github.fthomys.resettlered4;

import android.Manifest;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.Settings;
import android.util.Log;
import android.view.WindowInsets;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.io.IOException;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

import org.libsdl.app.SDLActivity;

public class ResettleredActivity extends SDLActivity {
    private static final String TAG = "ReSettlered4";
    private static final int FOLDER = 4100, INSTALLER = 4101, DATA = 4102, ACCESS = 4103;
    private static final String STORAGE = "com.android.externalstorage.documents";

    // Release activities must never accept paths to code from another app.
    @Override
    protected String[] getArguments() {
        boolean debug = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String[] args = debug ? getIntent().getStringArrayExtra("args") : null;
        return args != null ? args : new String[0];
    }

    private static void copy(InputStream input, File file) throws IOException {
        try (InputStream in = input; OutputStream out = new FileOutputStream(file)) {
            if (in == null)
                throw new IOException("Cannot read the selected file");
            byte[] buf = new byte[131072];
            for (int n; (n = in.read(buf)) > 0; )
                out.write(buf, 0, n);
        }
    }

    // TinyCC and the recompiler need ordinary paths. Write the stamp last
    // so a failed copy retries when the player opens the app again.
    public String prepareFiles() {
        File root = getFilesDir();
        File stamp = new File(root, "files.txt");
        try (BufferedReader list = new BufferedReader(new InputStreamReader(getAssets().open("files.txt")))) {
            String version = list.readLine();
            if (!stamp.exists() || !version.equals(new String(java.nio.file.Files.readAllBytes(stamp.toPath())))) {
                deleteTree(new File(root, "tcc"));
                for (String line; (line = list.readLine()) != null; ) {
                    File dest = new File(root, line);
                    dest.getParentFile().mkdirs();
                    copy(getAssets().open(line), dest);
                }
                java.nio.file.Files.write(stamp.toPath(), version.getBytes());
            }
            return getApplicationInfo().nativeLibraryDir;
        } catch (IOException e) {
            Log.e(TAG, "Cannot install the compiler headers", e);
            return null;
        }
    }

    private static native void selected(String path, String error);
    private static native void dataPicked(String path, String error);
    private static native void accessDone(boolean granted);
    private static native void keyboardChanged(int covered, int height);
    private static native void cutoutChanged(int left, int top, int right, int bottom);

    // video.c keeps the frame clear of the screen keyboard and a camera cutout (from Android 11
    // SDL lays the window under it); SDL's surface has its own insets listener, so this is on its parent.
    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mLayout == null || Build.VERSION.SDK_INT < Build.VERSION_CODES.R)
            return;
        mLayout.setOnApplyWindowInsetsListener((v, insets) -> {
            keyboardChanged(insets.getInsets(WindowInsets.Type.ime()).bottom, v.getHeight());
            Insets cut = insets.getInsets(WindowInsets.Type.displayCutout());
            cutoutChanged(cut.left, cut.top, cut.right, cut.bottom);
            return v.onApplyWindowInsets(insets);
        });
    }

    // The data folder is in shared storage so players can open it; native code
    // needs plain paths there, which only all files access gives.
    public boolean hasAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
            return Environment.isExternalStorageManager();
        return checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    public void askAccess() {
        runOnUiThread(() -> {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
                requestPermissions(new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE}, ACCESS);
                return;
            }
            try {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())), ACCESS);
            } catch (Exception e) {
                try {
                    startActivityForResult(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION), ACCESS);
                } catch (Exception f) {
                    accessDone(false);
                }
            }
        });
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        if (requestCode == ACCESS)
            accessDone(hasAccess());
        else
            super.onRequestPermissionsResult(requestCode, permissions, grantResults);
    }

    public String defaultDataFolder() {
        return new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS),
            "ReSettlered4").getPath();
    }

    public void pickDataFolder() {
        runOnUiThread(() -> {
            try {
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).putExtra(
                    DocumentsContract.EXTRA_INITIAL_URI, DocumentsContract.buildDocumentUri(STORAGE, "primary:Documents")),
                    DATA);
            } catch (Exception e) {
                dataPicked(null, e.toString());
            }
        });
    }

    // The picker answers with a document tree; on the device's own volumes its id is the path.
    private static String treePath(Uri tree) {
        if (!STORAGE.equals(tree.getAuthority()))
            return null;
        String id = DocumentsContract.getTreeDocumentId(tree);
        int colon = id.indexOf(':');
        if (colon < 0)
            return null;
        String volume = id.substring(0, colon), path = id.substring(colon + 1);
        File base = volume.equals("primary") ? Environment.getExternalStorageDirectory()
            : volume.equals("home") ? Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS)
            : new File("/storage", volume);
        return path.isEmpty() ? base.getPath() : new File(base, path).getPath();
    }

    private File destination;

    public void pick(boolean installer, String stage) {
        runOnUiThread(() -> {
            destination = installer ? new File(getCacheDir(), "setup.exe") : new File(stage);
            try {
                if (installer)
                    startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                        .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), INSTALLER);
                else
                    startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), FOLDER);
            } catch (Exception e) {
                selected(null, e.toString());
            }
        });
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == ACCESS) {
            accessDone(hasAccess());
            return;
        }
        if (requestCode == DATA) {
            Uri tree = resultCode == RESULT_OK && data != null ? data.getData() : null;
            String path = tree != null ? treePath(tree) : null;
            dataPicked(path, tree != null && path == null ? "remote" : null);
            return;
        }
        if (requestCode != FOLDER && requestCode != INSTALLER) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        // Android can recreate the activity while the picker is in front.
        File dest = destination;
        destination = null;
        if (dest == null)
            return;
        Uri uri = resultCode == RESULT_OK && data != null ? data.getData() : null;
        if (uri == null) {
            selected(null, null);
            return;
        }
        new Thread(() -> {
            try {
                deleteTree(dest);
                if (requestCode == INSTALLER)
                    copy(getContentResolver().openInputStream(uri), dest);
                else
                    copyTree(getContentResolver(), uri, DocumentsContract.getTreeDocumentId(uri), dest, 0);
                selected(dest.getPath(), null);
            } catch (Exception e) {
                deleteTree(dest);
                selected(null, e.toString());
            }
        }, "import").start();
    }

    private static void copyTree(ContentResolver cr, Uri tree, String id, File dest, int depth) throws Exception {
        if (depth > 32 || !dest.mkdir())
            throw new IOException("Cannot create " + dest);
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, id);
        String[] columns = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE};
        try (Cursor c = cr.query(children, columns, null, null, null)) {
            if (c == null)
                throw new IOException("Cannot list " + children);
            while (c.moveToNext()) {
                String child = c.getString(0), name = c.getString(1), mime = c.getString(2);
                if (name == null || name.isEmpty() || name.contains("/") || name.equals("..") || name.equals("."))
                    continue;
                if (depth == 0 && !name.matches("(?i)Config|Exe|Gfx|Logo|Map|Snd|Video|game\\.lib|gfx\\.lib"))
                    continue;
                File to = new File(dest, name);
                if (Document.MIME_TYPE_DIR.equals(mime))
                    copyTree(cr, tree, child, to, depth + 1);
                else
                    copy(cr.openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, child)), to);
            }
        }
    }

    public static String fetch(String url, String path, String accept) {
        HttpURLConnection c = null;
        try {
            c = (HttpURLConnection) new URL(url).openConnection();
            c.setConnectTimeout(15000);
            c.setReadTimeout(30000);
            c.setRequestProperty("User-Agent", "ReSettlered4");
            c.setRequestProperty("Accept", accept);
            int code = c.getResponseCode();
            if (code / 100 != 2)
                return "HTTP " + code + " " + c.getResponseMessage();
            copy(c.getInputStream(), new File(path));
            return null;
        } catch (Exception e) {
            Log.w(TAG, "cannot fetch " + url, e);
            return e.toString();
        } finally {
            if (c != null)
                c.disconnect();
        }
    }

    private static void deleteTree(File f) {
        File[] list = f.listFiles();
        if (list != null)
            for (File g : list)
                deleteTree(g);
        f.delete();
    }
}
