package tr.masa.asistan;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** Telefon açılınca ekranı başlatır. */
public class Acilis extends BroadcastReceiver {
    @Override
    public void onReceive(Context c, Intent i) {
        Intent ac = new Intent(c, AnaEkran.class);
        ac.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        c.startActivity(ac);
    }
}
