package tr.masa.asistan;

import android.app.Activity;
import android.os.Bundle;
import android.os.Handler;
import android.view.View;
import android.view.WindowManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

/**
 * Masaüstü ekranı: tam ekran bir WebView.
 * Arayüz internetteki adresten yüklenir, böylece güncellemeler kendiliğinden gelir.
 * İnternet yoksa uygulamanın içindeki kopya açılır.
 */
public class AnaEkran extends Activity {
    // Arayüzün internetteki adresi. Boşsa sadece uygulamanın içindeki kopya kullanılır.
    static final String ADRES = "__ADRES__";
    static final String YEDEK = "file:///android_asset/index.html";
    static final long YENILEME_MS = 6 * 60 * 60 * 1000L; // 6 saatte bir sessizce yenile

    WebView web;
    final Handler zamanlayici = new Handler();
    boolean yedekte = false;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
                | WindowManager.LayoutParams.FLAG_SHOW_WHEN_LOCKED
                | WindowManager.LayoutParams.FLAG_DISMISS_KEYGUARD
                | WindowManager.LayoutParams.FLAG_TURN_SCREEN_ON);
        web = new WebView(this);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setDatabaseEnabled(true);
        s.setMediaPlaybackRequiresUserGesture(false);
        s.setCacheMode(WebSettings.LOAD_DEFAULT);
        s.setAllowFileAccess(true);
        s.setAllowUniversalAccessFromFileURLs(true);
        web.setBackgroundColor(0xFF111318);
        web.addJavascriptInterface(new Kopru(), "Android");
        web.setWebViewClient(new WebViewClient() {
            @Override
            public void onReceivedError(WebView v, WebResourceRequest r, WebResourceError e) {
                if (r.isForMainFrame() && !yedekte) {
                    yedekte = true;
                    v.loadUrl(YEDEK);
                    // İnternet gelince tekrar dene
                    zamanlayici.postDelayed(new Runnable() { public void run() { anaAdresiAc(); } }, 60 * 1000L);
                }
            }
        });
        setContentView(web);
        anaAdresiAc();
        zamanlayici.postDelayed(new Runnable() {
            public void run() { guncelle(); zamanlayici.postDelayed(this, YENILEME_MS); }
        }, YENILEME_MS);
    }

    /** Kayıtlı adres (iPhone'dan "adres: ..." ile değiştirilebilir), yoksa yerleşik adres. */
    String adres() {
        return getSharedPreferences("masa", MODE_PRIVATE).getString("adres", ADRES);
    }

    void anaAdresiAc() {
        String a = adres();
        boolean uzak = a.startsWith("https://");
        yedekte = !uzak;
        web.loadUrl(uzak ? a : YEDEK);
    }

    void guncelle() {
        web.clearCache(true);
        anaAdresiAc();
    }

    /** Sayfadaki JavaScript'in çağırabildiği komutlar. */
    class Kopru {
        @JavascriptInterface public void guncelle() {
            runOnUiThread(new Runnable() { public void run() { AnaEkran.this.guncelle(); } });
        }
        @JavascriptInterface public boolean uygulama() { return true; }
        /** Sadece github.io adreslerine izin verilir. */
        @JavascriptInterface public void adresAyarla(final String a) {
            if (a == null || !a.matches("https://[a-z0-9-]+\\.github\\.io/[A-Za-z0-9._/-]*")) return;
            getSharedPreferences("masa", MODE_PRIVATE).edit().putString("adres", a).apply();
            runOnUiThread(new Runnable() { public void run() { AnaEkran.this.guncelle(); } });
        }
        @JavascriptInterface public String suankiAdres() { return adres(); }
        /** Şarj seviyesi (0-1) ve şarjda olup olmadığı. */
        @JavascriptInterface public String pil() {
            android.content.Intent i = registerReceiver(null, new android.content.IntentFilter(android.content.Intent.ACTION_BATTERY_CHANGED));
            if (i == null) return "{\"seviye\":-1}";
            int sv = i.getIntExtra(android.os.BatteryManager.EXTRA_LEVEL, -1), ol = i.getIntExtra(android.os.BatteryManager.EXTRA_SCALE, 100);
            int dr = i.getIntExtra(android.os.BatteryManager.EXTRA_STATUS, -1);
            boolean sarj = dr == android.os.BatteryManager.BATTERY_STATUS_CHARGING || dr == android.os.BatteryManager.BATTERY_STATUS_FULL;
            return "{\"seviye\":" + (sv < 0 ? -1 : (float) sv / ol) + ",\"sarjda\":" + sarj + "}";
        }
    }

    @Override
    public void onWindowFocusChanged(boolean odak) {
        super.onWindowFocusChanged(odak);
        if (odak) tamEkran();
    }

    void tamEkran() {
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    @Override public void onBackPressed() { /* Geri tuşu ekranı kapatmasın */ }

    @Override protected void onResume() { super.onResume(); web.onResume(); tamEkran(); }
    @Override protected void onPause() { web.onPause(); super.onPause(); }
}
