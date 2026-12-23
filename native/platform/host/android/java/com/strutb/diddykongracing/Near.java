/* Near.java: the radio's half of host/near on Android, with Bluetooth LE. (Wi-Fi without a network is Direct.java.)
 *
 * The host is a peripheral. It listens on an L2CAP channel, whose number (PSM) the system chooses, and advertises a
 * service in which that number can be read. The others look for the service, connect, read the number and open the
 * channel. The iPhone does the same (near_ios.m), so either can host the other.
 *
 * Everything is on the main thread but the reading and writing of a link, which wait and have a thread each. The C half
 * is platform/host/android/near_android.c. */
package com.strutb.diddykongracing;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattServer;
import android.bluetooth.BluetoothGattServerCallback;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothServerSocket;
import android.bluetooth.BluetoothSocket;
import android.bluetooth.le.AdvertiseCallback;
import android.bluetooth.le.AdvertiseData;
import android.bluetooth.le.AdvertiseSettings;
import android.bluetooth.le.BluetoothLeAdvertiser;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanFilter;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelUuid;
import android.os.SystemClock;
import android.util.Log;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.UUID;

@SuppressLint("MissingPermission")              /* begin() looks whether they are there */
final class Near {
    /* near_android.c */
    private static native int nativeUp();
    private static native void nativeDown(int link);
    private static native boolean nativeIn(int link, byte[] b, int n);
    private static native int nativeOut(int link, byte[] b, int waitMs);
    private static native void nativeState(int state, boolean network);

    private static final int OFF = 0, HOST = 1, SEARCH = 2;                     /* host.h; 3: neither, links stay */
    private static final int IDLE = 0, ON = 1, REFUSED = 2, NO_RADIO = 3;       /* the same */
    private static final UUID SERVICE = UUID.fromString("7b1d0001-52c5-4f0e-9a36-444b524e4554");       /* near.h */
    private static final UUID PSM = UUID.fromString("7b1d0002-52c5-4f0e-9a36-444b524e4554");
    private static final int FRAME = 1402, LINGER_MS = 300;
    private static final int CONNECT_MS = 8000, AGAIN_MS = 2000;
    private static final int ASK = 1;                                           /* the request's number */
    private static final String TAG = "diddykongracing";

    private static final Handler main = new Handler(Looper.getMainLooper());
    private static Context app;
    private static BluetoothManager manager;
    private static BluetoothAdapter adapter;
    private static int mode, turn;                      /* turn goes up with each mode */
    private static boolean alone, asked, askedToTurnOn;

    private static final Map<Integer, Link> links = new HashMap<>();

    /* the host's */
    private static BluetoothServerSocket server;
    private static BluetoothGattServer gattServer;
    private static BluetoothLeAdvertiser advertiser;
    /* the others' */
    private static BluetoothLeScanner scanner;
    private static Try trying;                          /* one at a time: phones do not do well with more */
    private static final Map<String, Long> failed = new HashMap<>();

    private Near() {
    }

    /* called once, at the start: whether this device has any of it */
    static boolean can(Context c) {
        PackageManager p = c.getPackageManager();
        return p.hasSystemFeature(PackageManager.FEATURE_BLUETOOTH_LE) || p.hasSystemFeature(PackageManager.FEATURE_WIFI_DIRECT);
    }

    /* how it stands, for the menus */
    static void tell() {
        boolean may = has(forBluetooth()), mayDirect = has(forDirect());
        boolean on = may && adapter != null && adapter.isEnabled() || Direct.ready();
        nativeState(mode == OFF ? IDLE : on ? ON : may && mayDirect ? NO_RADIO : REFUSED, mode == HOST && Direct.hosts());
    }

    /* ---- called from the game's thread ---- */
    static void set(int to, boolean isAlone) {
        main.post(() -> change(to, isAlone));
    }

    static void drop(int link) {
        main.post(() -> {
            Link l = links.get(link);
            if (l != null)
                l.close();
        });
    }

    /* ---- what the game wants ---- */
    private static void change(int to, boolean isAlone) {
        int now = ++turn;
        Activity a = GameActivity.current();
        if (app == null && a != null)
            app = a.getApplicationContext();
        if (app == null)
            return;
        mode = to;
        alone = isAlone;
        if (to != SEARCH)
            stopSearch();
        if (to != HOST)
            stopHost();
        if (to == HOST || to == SEARCH)
            begin(true);
        Direct.set(app, to, isAlone);
        tell();
        if (to == OFF)
            main.postDelayed(() -> {
                if (turn == now)
                    closeLinks();
            }, LINGER_MS);
    }

    /* as soon as everything it needs is there: comes back here when the player has answered, or turned Bluetooth on */
    private static void begin(boolean ask) {
        if (mode != HOST && mode != SEARCH)
            return;
        if (ask)
            ask();
        if (!find() || !has(forBluetooth()))
            return;
        if (!adapter.isEnabled()) {
            Activity a = GameActivity.current();
            if (ask && alone && !askedToTurnOn && a != null) {
                askedToTurnOn = true;
                a.startActivity(new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE));
            }
            return;
        }
        if (mode == HOST)
            startHost();
        else
            startSearch();
    }

    private static boolean find() {
        if (adapter != null)
            return true;
        if (!app.getPackageManager().hasSystemFeature(PackageManager.FEATURE_BLUETOOTH_LE))
            return false;
        manager = app.getSystemService(BluetoothManager.class);
        adapter = manager != null ? manager.getAdapter() : null;
        if (adapter == null)
            return false;
        app.registerReceiver(new BroadcastReceiver() {
            @Override
            public void onReceive(Context c, Intent i) {
                int state = i.getIntExtra(BluetoothAdapter.EXTRA_STATE, BluetoothAdapter.ERROR);
                if (state == BluetoothAdapter.STATE_ON) {
                    begin(false);
                } else if (state == BluetoothAdapter.STATE_TURNING_OFF) {
                    stopSearch();
                    stopHost();
                    closeLinks();
                }
                tell();
            }
        }, new IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED));
        return true;
    }

    /* ---- what the player has to allow ---- */
    private static final String[] PLACE = { Manifest.permission.ACCESS_FINE_LOCATION,
                                            Manifest.permission.ACCESS_COARSE_LOCATION };

    private static String[] forBluetooth() {
        if (Build.VERSION.SDK_INT >= 31)
            return new String[] { Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_ADVERTISE,
                                  Manifest.permission.BLUETOOTH_CONNECT };
        return mode == SEARCH ? PLACE : new String[0];
    }

    /* (from Android 13 on it is one question with Bluetooth's; before, it counted as asking for the place) */
    static String[] forDirect() {
        return Build.VERSION.SDK_INT >= 33 ? new String[] { Manifest.permission.NEARBY_WIFI_DEVICES } : PLACE;
    }

    static boolean has(String[] permissions) {
        for (String p : permissions)
            if (app.checkSelfPermission(p) != PackageManager.PERMISSION_GRANTED)
                return false;
        return true;
    }

    /* Once: who says no is not asked at every race. Before Android 13 the place is asked for only where it is needed. */
    private static void ask() {
        List<String> missing = new ArrayList<>();
        Activity a = GameActivity.current();
        if (!has(forBluetooth()))
            missing.addAll(Arrays.asList(forBluetooth()));
        if (!has(forDirect()) && (alone || Build.VERSION.SDK_INT >= 33) && !missing.containsAll(Arrays.asList(forDirect())))
            missing.addAll(Arrays.asList(forDirect()));
        if (missing.isEmpty() || asked || a == null)
            return;
        asked = true;
        a.requestPermissions(missing.toArray(new String[0]), ASK);
    }

    /* GameActivity: the player has answered */
    static void answered(int request) {
        if (request != ASK)
            return;
        begin(true);
        Direct.lookNow();
        tell();
    }

    private static void closeLinks() {
        for (Link l : new ArrayList<>(links.values()))
            l.close();
    }

    /* ---- the host ---- */
    private static final AdvertiseCallback advertising = new AdvertiseCallback() {
        @Override
        public void onStartFailure(int error) {
            Log.w(TAG, "near: cannot be found, error " + error);
        }
    };

    private static void startHost() {
        if (server != null)
            return;
        try {
            server = adapter.listenUsingInsecureL2capChannel();         /* insecure: without pairing the phones */
        } catch (IOException e) {
            Log.w(TAG, "near: no channel: " + e);
            return;
        }
        final BluetoothServerSocket own = server;
        final int psm = own.getPsm();
        gattServer = manager.openGattServer(app, new BluetoothGattServerCallback() {
            @Override
            public void onServiceAdded(int status, BluetoothGattService s) {
                main.post(() -> {
                    if (server == own && status == BluetoothGatt.GATT_SUCCESS)
                        advertise();
                });
            }

            @Override
            public void onCharacteristicReadRequest(BluetoothDevice d, int id, int offset, BluetoothGattCharacteristic c) {
                byte[] number = { (byte) psm, (byte) (psm >> 8) };
                boolean ok = PSM.equals(c.getUuid()) && offset <= number.length;
                main.post(() -> {
                    if (server == own && gattServer != null)
                        gattServer.sendResponse(d, id, ok ? BluetoothGatt.GATT_SUCCESS : BluetoothGatt.GATT_FAILURE, offset,
                                                ok ? Arrays.copyOfRange(number, offset, number.length) : null);
                });
            }
        });
        if (gattServer == null) {
            stopHost();
            return;
        }
        BluetoothGattService s = new BluetoothGattService(SERVICE, BluetoothGattService.SERVICE_TYPE_PRIMARY);
        s.addCharacteristic(new BluetoothGattCharacteristic(PSM, BluetoothGattCharacteristic.PROPERTY_READ,
                                                            BluetoothGattCharacteristic.PERMISSION_READ));
        gattServer.addService(s);
        new Thread(() -> {
            try {
                for (;;) {
                    BluetoothSocket guest = own.accept();
                    main.post(() -> open(guest, null, null));
                }
            } catch (IOException e) {
                /* closed */
            }
        }, "near accept").start();
    }

    private static void advertise() {
        advertiser = adapter.getBluetoothLeAdvertiser();
        if (advertiser == null) {
            Log.w(TAG, "near: this device cannot be found by others");
            return;
        }
        advertiser.startAdvertising(
            new AdvertiseSettings.Builder().setAdvertiseMode(AdvertiseSettings.ADVERTISE_MODE_LOW_LATENCY)
                .setTxPowerLevel(AdvertiseSettings.ADVERTISE_TX_POWER_HIGH).setConnectable(true).setTimeout(0).build(),
            new AdvertiseData.Builder().setIncludeDeviceName(false).addServiceUuid(new ParcelUuid(SERVICE)).build(),
            advertising);
    }

    /* The links stay, whatever they began with. */
    private static void stopHost() {
        if (advertiser != null && adapter.isEnabled())
            advertiser.stopAdvertising(advertising);
        advertiser = null;
        if (server != null)
            try {
                server.close();
            } catch (IOException e) {
                /* it is gone all the same */
            }
        server = null;
        if (gattServer != null)
            gattServer.close();
        gattServer = null;
    }

    /* ---- the others ---- */
    private static final ScanCallback found = new ScanCallback() {
        @Override
        public void onScanResult(int type, ScanResult r) {
            BluetoothDevice d = r.getDevice();
            Long last = failed.get(d.getAddress());
            if (mode != SEARCH || trying != null || last != null && SystemClock.elapsedRealtime() - last < AGAIN_MS)
                return;
            for (Link l : links.values())
                if (d.getAddress().equals(l.address))
                    return;
            trying = new Try(d);
        }

        @Override
        public void onScanFailed(int error) {
            Log.w(TAG, "near: cannot search, error " + error);
        }
    };

    private static void startSearch() {
        if (scanner != null)
            return;
        failed.clear();
        scanner = adapter.getBluetoothLeScanner();
        if (scanner != null)
            scanner.startScan(
                Collections.singletonList(new ScanFilter.Builder().setServiceUuid(new ParcelUuid(SERVICE)).build()),
                new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), found);
    }

    private static void stopSearch() {
        if (scanner != null && adapter.isEnabled())
            scanner.stopScan(found);
        scanner = null;
        if (trying != null)
            trying.fail();
    }

    /* The way to a host's channel. The callbacks come on a thread of the system's. */
    private static final class Try extends BluetoothGattCallback {
        private final BluetoothDevice device;
        private final BluetoothGatt gatt;
        private boolean over;                           /* linked, or failed */

        @SuppressWarnings("this-escape")
        Try(BluetoothDevice d) {
            device = d;
            gatt = d.connectGatt(app, false, this, BluetoothDevice.TRANSPORT_LE);
            main.postDelayed(this::fail, CONNECT_MS);
        }

        void fail() {
            if (over)
                return;
            end();
            failed.put(device.getAddress(), SystemClock.elapsedRealtime());
            if (gatt != null)
                gatt.close();
        }

        private void end() {
            over = true;
            if (trying == this)
                trying = null;
        }

        @Override
        public void onConnectionStateChange(BluetoothGatt g, int status, int state) {
            if (state == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                g.requestConnectionPriority(BluetoothGatt.CONNECTION_PRIORITY_HIGH);    /* every 11 to 15 ms */
                g.discoverServices();
            } else {
                main.post(this::fail);          /* (a link that is up hears it from its socket) */
            }
        }

        @Override
        @SuppressWarnings("deprecation")
        public void onServicesDiscovered(BluetoothGatt g, int status) {
            BluetoothGattService s = g.getService(SERVICE);
            BluetoothGattCharacteristic c = s != null ? s.getCharacteristic(PSM) : null;
            if (c == null || !g.readCharacteristic(c))
                main.post(this::fail);
        }

        @Override
        @SuppressWarnings("deprecation")
        public void onCharacteristicRead(BluetoothGatt g, BluetoothGattCharacteristic c, int status) {
            if (Build.VERSION.SDK_INT < 33)
                read(c.getValue(), status);
        }

        @Override
        public void onCharacteristicRead(BluetoothGatt g, BluetoothGattCharacteristic c, byte[] value, int status) {
            read(value, status);
        }

        private void read(byte[] v, int status) {
            if (status != BluetoothGatt.GATT_SUCCESS || v == null || v.length != 2) {
                main.post(this::fail);
                return;
            }
            int psm = v[0] & 0xFF | (v[1] & 0xFF) << 8;
            new Thread(() -> {                  /* connect waits */
                BluetoothSocket s = null;
                try {
                    s = device.createInsecureL2capChannel(psm);
                    s.connect();
                } catch (IOException e) {
                    shut(s);
                    main.post(this::fail);
                    return;
                }
                BluetoothSocket up = s;
                main.post(() -> {
                    if (over) {
                        shut(up);
                        return;
                    }
                    end();
                    open(up, gatt, device.getAddress());
                });
            }, "near connect").start();
        }
    }

    /* ---- the links ---- */
    private static void shut(BluetoothSocket s) {
        if (s != null)
            try {
                s.close();
            } catch (IOException e) {
                /* it is gone all the same */
            }
    }

    private static void open(BluetoothSocket s, BluetoothGatt gatt, String address) {
        int number = mode != OFF ? nativeUp() : 0;
        if (number == 0) {
            shut(s);
            if (gatt != null)
                gatt.close();
            return;
        }
        Link l = new Link(number, s, gatt, address);
        links.put(number, l);
        new Thread(l::read, "near read").start();
        new Thread(l::write, "near write").start();
    }

    private static final class Link {
        private final int number;
        private final BluetoothSocket socket;
        private final BluetoothGatt gatt;               /* a guest's: it keeps the connection fast */
        final String address;                           /* of the host; null: this phone is it */

        Link(int n, BluetoothSocket s, BluetoothGatt g, String a) {
            number = n;
            socket = s;
            gatt = g;
            address = a;
        }

        void close() {
            if (links.remove(number) == null)
                return;
            nativeDown(number);
            shut(socket);
            if (gatt != null)
                gatt.close();
            if (address != null)
                failed.put(address, SystemClock.elapsedRealtime());
        }

        private void read() {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_DISPLAY);
            byte[] b = new byte[4096];
            try {
                for (int n; (n = socket.getInputStream().read(b)) >= 0;)
                    if (!nativeIn(number, b, n))
                        break;
            } catch (IOException e) {
                /* the other phone has gone */
            }
            main.post(this::close);
        }

        private void write() {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_DISPLAY);
            byte[] b = new byte[FRAME];
            try {
                for (int n; (n = nativeOut(number, b, 1000)) >= 0;)
                    if (n > 0)
                        socket.getOutputStream().write(b, 0, n);
            } catch (IOException e) {
                /* the same */
            }
            main.post(this::close);
        }
    }
}
