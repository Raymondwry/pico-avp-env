package local.pico.horizon;

import android.app.Activity;
import android.content.Intent;
import android.database.ContentObserver;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.util.Log;
import android.view.Gravity;
import android.widget.TextView;

/** Let WorldSpace handle the physical crown in its own Progressive container. */
public final class ImmersionStage extends Activity {
    private final Handler main = new Handler(Looper.getMainLooper());
    private TextView label;
    private int level;
    private boolean armed, changed;
    private final Runnable apply = () -> {
        if (!changed || !hasWindowFocus() || isFinishing()) return;
        setResult(RESULT_OK, new Intent().putExtra("level", level));
        Log.i("Horizon", "Stage result " + level);
        finish();
    };
    private final Runnable cancel = () -> finish();
    private final ContentObserver observer = new ContentObserver(main) {
        @Override public void onChange(boolean self) { readLevel(); }
    };
    private void readLevel() {
        if (!hasWindowFocus() || isFinishing()) return;
        float value = Settings.System.getFloat(getContentResolver(), Crown.KEY, -1);
        if (!(value >= 0 && value <= 1)) return;
        int next = Math.round(value * 100);
        if (!armed) {
            // Ignore the transition from the previous space to the declared default.
            if (next != 50) return;
            armed = true;
            Log.i("Horizon", "Progressive ready");
        } else if (next != level) {
            changed = true;
            main.removeCallbacks(apply);
            main.postDelayed(apply, 2000);
        }
        level = next;
        label.setText("沉浸度  " + level + "%\n转动旋钮，停止两秒后应用");
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        label = new TextView(this);
        label.setTextSize(24);
        label.setGravity(Gravity.CENTER);
        label.setText("正在进入旋钮调节模式");
        setContentView(label);
        getContentResolver().registerContentObserver(Settings.System.getUriFor(Crown.KEY), false, observer);
    }
    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        main.removeCallbacks(apply);
        main.removeCallbacks(cancel);
        if (focus) {
            main.postDelayed(cancel, 30000);
            readLevel();
        } else {
            armed = changed = false;
        }
    }
    @Override public void onDestroy() {
        getContentResolver().unregisterContentObserver(observer);
        main.removeCallbacksAndMessages(null);
        super.onDestroy();
    }
}
