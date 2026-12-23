/* Direct.java: Android phones that share no network reach each other by Wi-Fi all the same, with Wi-Fi Direct.
 *
 * The host's phone makes a small network and the others come into it; from then on the game's ordinary sockets
 * (host_posix.c) reach everybody in it. The network's name and password are the same in every copy of the game, so
 * nothing has to be looked for, chosen or typed. Of two hosts close by a phone therefore finds one; the other is found
 * by Bluetooth. (An iPhone comes in only when its owner joins the
 * network in the settings, with the name and password in the host's lobby; by itself it plays with Android by Bluetooth.)
 *
 * Every two seconds it is looked at how things stand. All of it is on the main thread. */
package com.strutb.diddykongracing;

import android.annotation.SuppressLint;
import android.content.Context;
import android.content.pm.PackageManager;
import android.net.wifi.WifiManager;
import android.net.wifi.p2p.WifiP2pConfig;
import android.net.wifi.p2p.WifiP2pGroup;
import android.net.wifi.p2p.WifiP2pManager;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;

@SuppressLint("MissingPermission")              /* look() begins with it */
final class Direct {
    private static final int OFF = 0, HOST = 1, SEARCH = 2, KEEP = 3;           /* host.h */
    private static final String NAME = "DIRECT-DK-RACING";      /* (it has to begin with DIRECT- and two characters) */
    private static final String PASSWORD = "DKRACING64";
    private static final int LOOK_MS = 2000;
    private static final int TRY_MS = 15000;                    /* one attempt is given so long */
    private static final int FIRST_MS = 3000;                   /* a common network has so long to show a game first */
    private static final int LINGER_MS = 300;

    private static final Handler main = new Handler(Looper.getMainLooper());
    private static final Runnable look = Direct::look;
    private static Context app;
    private static WifiP2pManager manager;
    private static WifiP2pManager.Channel channel;
    private static int mode;
    private static boolean entered;                             /* asked to be in the network, or in it */
    private static boolean hosts;                               /* the network of this phone's own is there */
    private static long tried;

    private Direct() {
    }

    static boolean hosts() {
        return hosts;
    }

    /* it is allowed, and Wi-Fi is turned on */
    static boolean ready() {
        WifiManager wifi = app != null ? app.getSystemService(WifiManager.class) : null;
        return wifi != null && wifi.isWifiEnabled() && Near.has(Near.forDirect()) &&
               app.getPackageManager().hasSystemFeature(PackageManager.FEATURE_WIFI_DIRECT);
    }

    /* alone: this phone is in no network */
    static void set(Context context, int to, boolean alone) {
        app = context;
        if (to == mode || !app.getPackageManager().hasSystemFeature(PackageManager.FEATURE_WIFI_DIRECT))
            return;
        if (to == HOST && mode != OFF || mode == HOST && to != OFF)
            leave();                                            /* the other side of it */
        mode = to;
        main.removeCallbacks(look);
        main.postDelayed(look, to == OFF ? LINGER_MS : to == SEARCH && !alone && !entered ? FIRST_MS : 0);
    }

    /* the player has just allowed it, perhaps */
    static void lookNow() {
        if (mode == HOST || mode == SEARCH) {
            main.removeCallbacks(look);
            main.post(look);
        }
    }

    private static void look() {
        if (mode == OFF) {
            leave();
            return;
        }
        if (mode != KEEP)
            main.postDelayed(look, LOOK_MS);
        if (!ready()) {
            entered = hosts = false;
            Near.tell();
            return;
        }
        if (channel == null) {
            manager = app.getSystemService(WifiP2pManager.class);
            channel = manager != null ? manager.initialize(app, main.getLooper(), () -> {
                channel = null;                                 /* the system has let go of it */
                entered = false;
            }) : null;
            if (channel == null)
                return;
        }
        manager.requestGroupInfo(channel, Direct::stands);
    }

    /* group: the one this phone is in, or null */
    private static void stands(WifiP2pGroup group) {
        long now = SystemClock.elapsedRealtime();
        if (mode == OFF || channel == null)
            return;
        hosts = mode == HOST && group != null && group.isGroupOwner() && NAME.equals(group.getNetworkName());
        Near.tell();
        if (group != null) {
            if (!NAME.equals(group.getNetworkName()))
                return;                                         /* another app's, a printer's: that is left alone */
            entered = true;
            if (mode != KEEP && group.isGroupOwner() != (mode == HOST))
                leave();                                        /* left over from a game before */
            return;
        }
        if (mode == KEEP) {                                     /* not in it by now: no more of the radio's time for it */
            leave();
            return;
        }
        if (entered && now - tried < TRY_MS)
            return;
        leave();
        entered = true;
        tried = now;
        WifiP2pConfig config = new WifiP2pConfig.Builder().setNetworkName(NAME).setPassphrase(PASSWORD).build();
        WifiP2pManager.ActionListener answer = new WifiP2pManager.ActionListener() {
            @Override
            public void onSuccess() {
            }

            @Override
            public void onFailure(int reason) {
                Log.w("diddykongracing", "direct: no network, reason " + reason);
            }
        };
        if (mode == HOST)
            manager.createGroup(channel, config, answer);
        else
            manager.connect(channel, config, answer);
    }

    private static void leave() {
        if (entered && channel != null) {
            manager.cancelConnect(channel, null);
            manager.removeGroup(channel, null);
        }
        entered = hosts = false;
    }
}
