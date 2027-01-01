package local.pico.horizon;

import androidx.activity.ComponentActivity;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.Log;
import android.widget.FrameLayout;
import com.pico.spatial.core.container.ContextExtKt;
import com.pico.spatial.core.container.SpatialContainerManager;
import java.util.function.Consumer;

/** One system window per Stage. The Stage owns the renderer and all tracking. */
public final class StagePanel {
    private static final String NAME = "HorizonControls";
    private final HorizonStage stage;
    private final StageApp app;
    private final Consumer<String> select;
    private Window window;
    private boolean apps, visible, recalling;
    private int immersion;
    private long openingUntil;

    StagePanel(HorizonStage stage, Consumer<String> select) {
        this.stage = stage;
        this.select = select;
        app = (StageApp) stage.getApplication();
        immersion = ContextExtKt.requireStage(stage).getProperties().getImmersion();
        app.controls = this;
    }

    boolean hasFocus() {
        return window != null && window.hasWindowFocus() && !window.isFinishing();
    }

    void toggle(boolean apps) {
        if (window == null) {
            show(apps);
            return;
        }
        // Placement is assigned at creation. Wait for teardown before reusing NAME.
        this.apps = apps;
        recalling = true;
        openingUntil = 0;
        if (!window.isFinishing()) window.finish();
    }

    void show(boolean apps) {
        if (app.controls != this) return;
        if (window == null) recalling = false;
        this.apps = apps;
        if (window != null && !window.isFinishing()) {
            window.panel.setShowingApps(apps);
            if (visible && hasFocus()) return;
            if (SpatialContainerManager.restoreWindowContainer(NAME, null) || visible) return;
        }
        if (SystemClock.uptimeMillis() < openingUntil) return;
        openingUntil = SystemClock.uptimeMillis() + 2000;
        SpatialContainerManager.openWindowContainer(stage, NAME, Window.class, null, null);
    }

    void hide() {
        recalling = false;
        openingUntil = 0;
        if (window != null) {
            visible = false;
            window.finish();
        }
    }

    boolean isShowing() {
        return visible && window != null && !window.isFinishing();
    }

    void level(int percent) {
        if (percent < 0 || percent > 100) return;
        immersion = percent;
        if (window != null) window.panel.setLevel(percent);
    }

    void close() {
        hide();
        if (app.controls == this) app.controls = null;
    }

    public static final class Window extends ComponentActivity {
        private StagePanel owner;
        private Home.Panel panel;

        private void minimize() {
            if (SpatialContainerManager.minimizeWindowContainer(NAME, null)) owner.visible = false;
        }

        private void launchApp(android.content.Intent intent) {
            if (owner == null || owner.window != this || isFinishing()) return;
            // Launch from the spatial window, not the fullscreen Stage. Keep
            // the panel available if Android rejects the requested activity.
            owner.stage.setLaunching(true);
            try {
                startActivity(intent);
            } catch (RuntimeException error) {
                owner.stage.setLaunching(false);
                throw error;
            }
            minimize();
        }

        @Override protected void onCreate(Bundle saved) {
            super.onCreate(saved);
            owner = ((StageApp) getApplication()).controls;
            if (owner == null || owner.stage.isFinishing() ||
                    (owner.window != null && !owner.window.isFinishing() && !owner.window.isChangingConfigurations())) {
                finish();
                return;
            }
            owner.openingUntil = 0;
            owner.window = this;
            panel = new Home.Panel(this, owner.apps, owner.immersion, owner.select,
                    this::minimize, owner::hide, this::launchApp);
            // Keep the 4-column layout and its hit targets aligned even at the
            // smallest window size. The system owns the resize and move handles.
            FrameLayout frame = new FrameLayout(this);
            float density = getResources().getDisplayMetrics().density;
            int width = Math.round(960 * density), height = Math.round(600 * density);
            frame.addView(panel.getRoot(), new FrameLayout.LayoutParams(width, height, android.view.Gravity.CENTER));
            frame.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
                float scale = Math.min((float) (r-l)/width, (float) (b-t)/height);
                panel.getRoot().setScaleX(scale);
                panel.getRoot().setScaleY(scale);
            });
            setContentView(frame);
            Log.i(NAME, "open " + ContextExtKt.requireWindowContainer(this).getProperties().getName());
        }

        @Override protected void onStart() {
            super.onStart();
            if (owner != null && owner.window == this) owner.visible = true;
        }

        @Override public void onWindowFocusChanged(boolean focused) {
            super.onWindowFocusChanged(focused);
            if (focused && owner != null && owner.window == this) {
                owner.visible = true;
                owner.stage.startTracking();
            }
        }

        @Override protected void onStop() {
            if (owner != null && owner.window == this) owner.visible = false;
            super.onStop();
        }

        @Override protected void onDestroy() {
            if (owner != null && owner.window == this) {
                if (!owner.recalling) owner.apps = panel.getShowingApps();
                owner.window = null;
                owner.visible = false;
                if (owner.recalling) {
                    owner.stage.getWindow().getDecorView().post(() -> {
                        if (!owner.recalling || owner.window != null) return;
                        owner.recalling = false;
                        if (!owner.stage.isFinishing() && !owner.stage.isDestroyed())
                            owner.show(owner.apps);
                    });
                }
            }
            super.onDestroy();
        }
    }
}
