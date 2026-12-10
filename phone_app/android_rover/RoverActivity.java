package org.greenguard.rover;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.ConnectivityManager;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.os.Bundle;
import android.webkit.GeolocationPermissions;
import android.webkit.JavascriptInterface;
import android.webkit.PermissionRequest;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.view.WindowManager;

import org.json.JSONObject;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Collections;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class RoverActivity extends Activity {
    private static final String HOST = "appassets.androidplatform.net";
    private static final String ORIGIN = "https://" + HOST;
    private static final int PICK_FILE = 20;
    private static final int CAMERA = 21;
    private static final int LOCATION = 22;
    private final ExecutorService networkWorkers = Executors.newFixedThreadPool(3);
    private WebView web;
    private PermissionRequest cameraPermission;
    private GeolocationPermissions.Callback locationPermission;
    private ValueCallback<Uri[]> files;

    @Override public void onCreate(Bundle savedState) {
        super.onCreate(savedState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        web = new WebView(this);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setDomStorageEnabled(true);
        web.getSettings().setGeolocationEnabled(true);
        web.getSettings().setAllowFileAccess(false);
        web.getSettings().setMediaPlaybackRequiresUserGesture(false);
        web.addJavascriptInterface(new RoverBridge(), "GreenGuardAndroid");
        web.setWebViewClient(new WebViewClient() {
            @Override public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                return !ownPage(request.getUrl());
            }
            @Override public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
                return packagedAsset(request.getUrl());
            }
        });
        web.setWebChromeClient(new WebChromeClient() {
            @Override public void onPermissionRequest(PermissionRequest request) {
                if (!ownPage(request.getOrigin()) || !Arrays.asList(request.getResources())
                        .contains(PermissionRequest.RESOURCE_VIDEO_CAPTURE)) {
                    request.deny();
                    return;
                }
                if (checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) {
                    request.grant(new String[]{PermissionRequest.RESOURCE_VIDEO_CAPTURE});
                } else {
                    cameraPermission = request;
                    requestPermissions(new String[]{Manifest.permission.CAMERA}, CAMERA);
                }
            }
            @Override public void onPermissionRequestCanceled(PermissionRequest request) {
                if (cameraPermission == request) cameraPermission = null;
            }
            @Override public void onGeolocationPermissionsShowPrompt(String origin, GeolocationPermissions.Callback callback) {
                if (!ORIGIN.equals(origin)) {
                    callback.invoke(origin, false, false);
                } else if (checkSelfPermission(Manifest.permission.ACCESS_COARSE_LOCATION) == PackageManager.PERMISSION_GRANTED) {
                    callback.invoke(origin, true, false);
                } else {
                    locationPermission = callback;
                    requestPermissions(new String[]{Manifest.permission.ACCESS_COARSE_LOCATION, Manifest.permission.ACCESS_FINE_LOCATION}, LOCATION);
                }
            }
            @Override public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback, FileChooserParams params) {
                if (files != null) files.onReceiveValue(null);
                files = callback;
                try {
                    startActivityForResult(params.createIntent(), PICK_FILE);
                } catch (android.content.ActivityNotFoundException error) {
                    files.onReceiveValue(null);
                    files = null;
                }
                return true;
            }
        });
        setContentView(web);
        boolean pathOnly = getPackageName().equals("org.greenguard.rover.path");
        web.loadUrl(ORIGIN + (pathOnly ? "/path.html" : "/roles.html"));
    }

    private static boolean ownPage(Uri url) {
        return "https".equals(url.getScheme()) && HOST.equals(url.getHost()) && url.getPort() == -1;
    }

    private WebResourceResponse packagedAsset(Uri url) {
        if (ownPage(url)) {
            String path = url.getPath();
            if (path != null && !path.contains("..") && !path.contains("\\")) {
                String name = path.equals("/") ? "roles.html" : path.substring(1);
                try {
                    String mime = "application/octet-stream";
                    if (name.endsWith(".html")) mime = "text/html";
                    if (name.endsWith(".js") || name.endsWith(".mjs")) mime = "text/javascript";
                    if (name.endsWith(".css")) mime = "text/css";
                    if (name.endsWith(".json") || name.endsWith(".webmanifest")) mime = "application/json";
                    if (name.endsWith(".wasm")) mime = "application/wasm";
                    if (name.endsWith(".png")) mime = "image/png";
                    if (name.endsWith(".svg")) mime = "image/svg+xml";
                    return new WebResourceResponse(mime, mime.startsWith("text/") ? "UTF-8" : null,
                            getAssets().open(name));
                } catch (java.io.IOException ignored) {
                    // A missing bundled asset has the same response as an unserved URL.
                }
            }
        }
        return new WebResourceResponse("text/plain", "UTF-8", 404, "Not Found", Collections.emptyMap(),
                new ByteArrayInputStream(new byte[0]));
    }

    @Override public void onRequestPermissionsResult(int code, String[] names, int[] grants) {
        super.onRequestPermissionsResult(code, names, grants);
        if (code == CAMERA && cameraPermission != null) {
            if (checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) {
                cameraPermission.grant(new String[]{PermissionRequest.RESOURCE_VIDEO_CAPTURE});
            } else {
                cameraPermission.deny();
            }
            cameraPermission = null;
        }
        if (code == LOCATION && locationPermission != null) {
            locationPermission.invoke(ORIGIN,
                    checkSelfPermission(Manifest.permission.ACCESS_COARSE_LOCATION) == PackageManager.PERMISSION_GRANTED, false);
            locationPermission = null;
        }
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == PICK_FILE && files != null) {
            files.onReceiveValue(WebChromeClient.FileChooserParams.parseResult(result, data));
            files = null;
        }
    }

    @Override protected void onPause() {
        if (web != null) web.evaluateJavascript("window.dispatchEvent(new Event('greenguardpause'))", null);
        super.onPause();
    }

    @Override protected void onDestroy() {
        networkWorkers.shutdownNow();
        if (web != null) {
            web.destroy();
            web = null;
        }
        super.onDestroy();
    }

    private Network roverNetwork() {
        ConnectivityManager manager = getSystemService(ConnectivityManager.class);
        for (Network network : manager.getAllNetworks()) {
            NetworkCapabilities capabilities = manager.getNetworkCapabilities(network);
            LinkProperties link = manager.getLinkProperties(network);
            if (capabilities != null && capabilities.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) && link != null &&
                    link.getLinkAddresses().stream().anyMatch(address -> address.getAddress().getHostAddress().startsWith("192.168.4."))) {
                return network;
            }
        }
        return null;
    }

    private static boolean allowed(String method, String path) {
        if ("GET".equals(method)) return "/api/status".equals(path);
        if (!"POST".equals(method)) return false;
        return Arrays.asList("/api/path", "/api/main/claim", "/api/main/heartbeat", "/api/start", "/api/stop").contains(path);
    }

    private final class RoverBridge {
        @JavascriptInterface public void request(String id, String method, String path, String payload, String session) {
            if (id == null || !id.matches("[0-9]{1,12}")) return;
            if (!allowed(method, path) || payload == null || payload.length() > 80 || session == null ||
                    !session.matches("[A-Za-z0-9_-]{0,80}")) {
                deliver(id, 400, "Invalid rover request");
                return;
            }
            networkWorkers.execute(() -> {
                HttpURLConnection connection = null;
                try {
                    Network wifi = roverNetwork();
                    if (wifi == null) {
                        deliver(id, 0, "Join the GreenGuard-Rover Wi-Fi in Android settings and keep the connection if Android says it has no internet.");
                        return;
                    }
                    connection = (HttpURLConnection) wifi.openConnection(new URL("http://192.168.4.1" + path));
                    connection.setInstanceFollowRedirects(false);
                    connection.setConnectTimeout(500);
                    connection.setReadTimeout(650);
                    connection.setRequestMethod(method);
                    connection.setRequestProperty("X-GreenGuard-Client", "1");
                    if (!session.isEmpty()) connection.setRequestProperty("X-GreenGuard-Session", session);
                    if ("POST".equals(method)) {
                        byte[] bytes = payload.getBytes(StandardCharsets.UTF_8);
                        connection.setDoOutput(true);
                        connection.setRequestProperty("Content-Type", "text/plain; charset=utf-8");
                        connection.setFixedLengthStreamingMode(bytes.length);
                        try (OutputStream stream = connection.getOutputStream()) { stream.write(bytes); }
                    }
                    int response = connection.getResponseCode();
                    try (InputStream responseBody = response >= 400 ? connection.getErrorStream() : connection.getInputStream()) {
                        ByteArrayOutputStream read = new ByteArrayOutputStream();
                        if (responseBody != null) {
                            byte[] buffer = new byte[512];
                            int length;
                            while ((length = responseBody.read(buffer)) != -1 && read.size() + length <= 4096) {
                                read.write(buffer, 0, length);
                            }
                        }
                        deliver(id, response, new String(read.toByteArray(), StandardCharsets.UTF_8));
                    }
                } catch (java.io.IOException error) {
                    deliver(id, 0, "The rover did not answer over Wi-Fi.");
                } finally {
                    if (connection != null) connection.disconnect();
                }
            });
        }
    }

    private void deliver(String id, int status, String body) {
        runOnUiThread(() -> {
            if (web != null) web.evaluateJavascript("window.GreenGuardReply?.(" + JSONObject.quote(id) + "," +
                    status + "," + JSONObject.quote(body) + ")", null);
        });
    }
}
