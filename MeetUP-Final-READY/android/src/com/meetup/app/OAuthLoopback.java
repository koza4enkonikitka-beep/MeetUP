package com.meetup.app;

import android.content.Context;
import android.content.Intent;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;

public final class OAuthLoopback {
    private static ServerSocket serverSocket;
    private static Thread worker;
    private static Context appContext;

    private OAuthLoopback() {}

    public static synchronized int start(Context context) throws IOException {
        return start(context, 0);
    }

    public static synchronized int start(Context context, int port) throws IOException {
        stop();
        appContext = context.getApplicationContext();
        serverSocket = new ServerSocket();
        serverSocket.setReuseAddress(true);
        serverSocket.bind(new InetSocketAddress(InetAddress.getByName("127.0.0.1"), port));
        final int boundPort = serverSocket.getLocalPort();
        worker = new Thread(() -> serve(boundPort), "MeetUP-OAuth");
        worker.setDaemon(true);
        worker.start();
        appContext.startForegroundService(new Intent(appContext, OAuthLoopbackService.class));
        return boundPort;
    }

    public static synchronized void stop() {
        if (serverSocket != null) {
            try {
                serverSocket.close();
            } catch (IOException ignored) {}
            serverSocket = null;
        }
        worker = null;
        if (appContext != null) {
            appContext.stopService(new Intent(appContext, OAuthLoopbackService.class));
            appContext = null;
        }
    }

    private static void serve(int boundPort) {
        try {
            while (true) {
                ServerSocket current = serverSocket;
                if (current == null || current.isClosed())
                    return;
                Socket socket = current.accept();
                try {
                    socket.setSoTimeout(15000);
                    BufferedReader reader = new BufferedReader(
                        new InputStreamReader(socket.getInputStream(), StandardCharsets.US_ASCII));
                    String requestLine = reader.readLine();
                    String line;
                    while ((line = reader.readLine()) != null && !line.isEmpty()) {}

                    String[] parts = requestLine == null ? new String[0] : requestLine.split(" ");
                    String target = parts.length > 1 ? parts[1] : "/";
                    if (!target.startsWith("/oauth2redirect")) {
                        writeResponse(socket, 404, "Not Found", "");
                        socket.close();
                        continue;
                    }

                    writeResponse(socket, 200, "OK",
                        "<!doctype html><meta charset=\"utf-8\"><title>MeetUP</title>"
                            + "<body style=\"font-family:sans-serif;text-align:center;padding:40px\">"
                            + "<h2>Вход завершён</h2><p>Вернитесь в MeetUP.</p></body>");
                    socket.close();
                    MeetUpActivity.dispatchOAuthCallback(
                        "http://127.0.0.1:" + boundPort + target);
                    stop();
                    return;
                } catch (IOException ignored) {
                    try { socket.close(); } catch (IOException ignored2) {}
                }
            }
        } catch (IOException ignored) {
            stop();
        }
    }

    private static void writeResponse(Socket socket, int status, String message, String html)
            throws IOException {
        byte[] body = html.getBytes(StandardCharsets.UTF_8);
        OutputStream output = socket.getOutputStream();
        String headers = "HTTP/1.1 " + status + " " + message + "\r\n"
            + "Content-Type: text/html; charset=utf-8\r\n"
            + "Content-Length: " + body.length + "\r\n"
            + "Connection: close\r\n\r\n";
        output.write(headers.getBytes(StandardCharsets.US_ASCII));
        output.write(body);
        output.flush();
    }
}
