/* GameActivity.java: the system's native activity, and what the system tells only an activity of the app's own: the
 * player's answer to what nearby play asks for (Near.java). The game is in the library: host_android.c. */
package com.strutb.diddykongracing;

import android.app.Activity;
import android.app.NativeActivity;
import android.os.Bundle;

public final class GameActivity extends NativeActivity {
    private static Activity now;

    static Activity current() {
        return now;
    }

    @Override
    protected void onCreate(Bundle saved) {
        now = this;
        super.onCreate(saved);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        now = null;
    }

    @Override
    public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(request, permissions, results);
        if (android.os.Build.VERSION.SDK_INT >= 29)
            Near.answered(request);
    }
}
