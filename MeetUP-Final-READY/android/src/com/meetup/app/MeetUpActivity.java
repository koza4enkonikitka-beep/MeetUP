package com.meetup.app;

import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import org.qtproject.qt.android.bindings.QtActivity;

public class MeetUpActivity extends QtActivity {
    private static native void nativeOAuthCallback(String url);

    public static void dispatchOAuthCallback(String url) {
        nativeOAuthCallback(url);
    }

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        handleIntent(getIntent());
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        handleIntent(intent);
    }

    private void handleIntent(Intent intent) {
        if (intent == null || !Intent.ACTION_VIEW.equals(intent.getAction()))
            return;
        Uri uri = intent.getData();
        if (uri != null && "com.meetup.app".equals(uri.getScheme()))
            nativeOAuthCallback(uri.toString());
    }
}

