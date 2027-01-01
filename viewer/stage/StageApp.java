package local.pico.horizon;

import com.pico.spatial.core.app.SpatialApp;

public final class StageApp extends android.app.Application {
    // Both activities live in this process. Cleared when their Stage is destroyed.
    StagePanel controls;

    @Override public void onCreate() {
        super.onCreate();
        // The launcher activity's manifest metadata registers its Stage.
        Downloads.restoreLegacy(this);
        SpatialApp.INSTANCE.initialize(this);
    }
}
