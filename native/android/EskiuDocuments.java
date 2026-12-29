// <documents> on Android: the system's document screens. A picked document has no path, so it is
// copied into the app's cache, off the UI thread. documents.c calls open and save.
package org.eskiu.documents;

import android.app.Activity;
import android.content.ClipData;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.webkit.MimeTypeMap;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import org.eskiu.ui.UiActivity;

public final class EskiuDocuments {
    static void answer(int request, String word) { UiActivity.emit("documents", request + " " + word); }

    // "pdf,image/*" as MIME types: an extension Android does not know lets any file in.
    static String[] types(String list) {
        ArrayList<String> out = new ArrayList<>();
        for (String item : list.split(",")) {
            if (item.isEmpty()) continue;
            String type = item.contains("/") ? item : MimeTypeMap.getSingleton().getMimeTypeFromExtension(item.toLowerCase(java.util.Locale.ROOT));
            if (type == null) return new String[0];
            out.add(type);
        }
        return out.toArray(new String[0]);
    }

    public static void open(int request, String list, boolean multiple) {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        String[] types = types(list);
        intent.setType(types.length == 1 ? types[0] : "*/*");
        if (types.length > 1) intent.putExtra(Intent.EXTRA_MIME_TYPES, types);
        if (multiple) intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        UiActivity.startForResult(intent, (code, data) -> {
            ArrayList<Uri> uris = new ArrayList<>();
            ClipData several = data == null ? null : data.getClipData();
            if (several != null) for (int i = 0; i < several.getItemCount(); i++) uris.add(several.getItemAt(i).getUri());
            else if (data != null && data.getData() != null) uris.add(data.getData());
            if (code != Activity.RESULT_OK || uris.isEmpty()) { answer(request, "cancelled"); return; }
            new Thread(() -> copy(request, uris)).start();
        });
    }

    static void copy(int request, ArrayList<Uri> uris) {
        Activity activity = UiActivity.current();
        if (activity == null) return;
        ContentResolver resolver = activity.getContentResolver();
        StringBuilder out = new StringBuilder("ready");
        ArrayList<File> made = new ArrayList<>();
        try {
            File folder = new File(activity.getCacheDir(), "documents/" + java.util.UUID.randomUUID());
            for (int i = 0; i < uris.size(); i++) {
                Uri uri = uris.get(i);
                String name = name(resolver, uri);
                // A folder for each: two files can have the same name.
                File file = new File(new File(folder, String.valueOf(i)), safe(name));
                file.getParentFile().mkdirs();
                made.add(file);
                long size = 0;
                try (InputStream in = resolver.openInputStream(uri); OutputStream to = new FileOutputStream(file)) {
                    byte[] part = new byte[65536];
                    for (int n; (n = in.read(part)) > 0; size += n) to.write(part, 0, n);
                }
                String type = resolver.getType(uri);
                out.append('\u001e').append(file.getAbsolutePath()).append('\u001f').append(name.replaceAll("\\p{Cntrl}", " "))
                    .append('\u001f').append(type == null ? "" : type).append('\u001f').append(size);
            }
        } catch (Exception | OutOfMemoryError error) {
            for (File file : made) file.delete();
            answer(request, "failed");
            return;
        }
        answer(request, out.toString());
    }

    static String name(ContentResolver resolver, Uri uri) {
        try (Cursor cursor = resolver.query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst() && cursor.getString(0) != null) return cursor.getString(0);
        } catch (RuntimeException error) { }
        String last = uri.getLastPathSegment();
        return last == null ? "document" : last;
    }

    // The provider's name as a file name: another app can say "../../databases/x".
    static String safe(String name) {
        String clean = name.replaceAll("[/\\\\\\p{Cntrl}]", "-");
        if (clean.isEmpty() || clean.startsWith(".")) clean = "document" + clean;
        // 255 bytes at most, keeping the extension.
        if (clean.getBytes(StandardCharsets.UTF_8).length <= 200) return clean;
        int dot = clean.lastIndexOf('.');
        String end = dot > 0 && clean.length() - dot <= 12 ? clean.substring(dot) : "";
        return clean.substring(0, 40) + end;
    }

    public static void save(int request, byte[] title, String type, byte[] content) {
        if (content == null) { answer(request, "failed"); return; }
        String name = new String(title, StandardCharsets.UTF_8);
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType(type);
        intent.putExtra(Intent.EXTRA_TITLE, name);
        UiActivity.startForResult(intent, (code, data) -> {
            Uri uri = data == null ? null : data.getData();
            Activity activity = UiActivity.current();
            if (code != Activity.RESULT_OK || uri == null || activity == null) { answer(request, "cancelled"); return; }
            new Thread(() -> {
                ContentResolver resolver = activity.getContentResolver();
                // "wt": over a longer file, nothing of it is left.
                try (OutputStream to = resolver.openOutputStream(uri, "wt")) {
                    to.write(content);
                } catch (Exception error) {
                    answer(request, "failed");
                    return;
                }
                answer(request, "saved\u001e\u001f" + name(resolver, uri).replaceAll("\\p{Cntrl}", " ") + "\u001f" + type + "\u001f" + content.length);
            }).start();
        });
    }
}
