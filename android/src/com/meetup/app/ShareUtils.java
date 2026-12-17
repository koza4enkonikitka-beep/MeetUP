package com.meetup.app;

import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import androidx.core.content.FileProvider;
import java.io.File;
import java.io.IOException;
import java.io.OutputStream;

public final class ShareUtils {
    private ShareUtils() {}

    public static void share(Context context, String path) {
        File file = new File(path);
        Uri uri = FileProvider.getUriForFile(context, "com.meetup.app.fileprovider", file);
        Intent send = new Intent(Intent.ACTION_SEND);
        send.setType("image/png");
        send.putExtra(Intent.EXTRA_STREAM, uri);
        send.putExtra(Intent.EXTRA_SUBJECT, "MeetUP — билет гостя");
        send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        Intent chooser = Intent.createChooser(send, "Отправить билет");
        chooser.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        context.startActivity(chooser);
    }

    public static boolean writeBytes(Context context, String uriString, byte[] data) {
        try (OutputStream output = context.getContentResolver().openOutputStream(Uri.parse(uriString), "wt")) {
            if (output == null)
                return false;
            output.write(data);
            output.flush();
            return true;
        } catch (IOException | SecurityException exception) {
            return false;
        }
    }
}
