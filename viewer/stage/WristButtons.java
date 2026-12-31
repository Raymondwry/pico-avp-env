package local.pico.horizon;

import android.os.SystemClock;
import android.util.Log;
import android.view.Choreographer;

import com.pico.spatial.core.container.ManifestContainerSizeKt;
import com.pico.spatial.core.container.SpatialView;
import com.pico.spatial.core.ecs.AttachmentPanelComponent;
import com.pico.spatial.core.ecs.Entity;
import com.pico.spatial.core.ecs.TransformComponent;
import com.pico.spatial.core.math.Quat;
import com.pico.spatial.core.math.Transform;
import com.pico.spatial.core.math.Vector3;
import com.pico.spatial.tracking.DataProvider;
import com.pico.spatial.tracking.eye.EyeTrackingData;
import com.pico.spatial.tracking.eye.EyeTrackingProvider;
import com.pico.spatial.tracking.hand.HandAim;
import com.pico.spatial.tracking.hand.HandJoint;
import com.pico.spatial.tracking.hand.HandPinch;
import com.pico.spatial.tracking.hand.HandPose;
import com.pico.spatial.tracking.hand.HandTrackingData;
import com.pico.spatial.tracking.hand.HandTrackingProvider;
import com.pico.spatial.tracking.hmd.HMDPose;
import com.pico.spatial.tracking.hmd.HMDTrackingData;
import com.pico.spatial.tracking.hmd.HMDTrackingProvider;

import java.lang.reflect.Method;
import java.util.function.Consumer;
import java.util.function.ToLongFunction;

final class WristButtons {
    private static final String TAG = "WristButtons";
    private static final float WIDTH = .072f, HEIGHT = .036f, MARGIN = .009f;
    private static final int CELL_WIDTH = 304, CELL_HEIGHT = 184;
    private static final float OFFSET = CELL_HEIGHT * HEIGHT / 240f;
    private static final Vector3 LOOK = new Vector3(0, 0, -1);
    private final HorizonStage activity;
    private final Consumer<Boolean> openPanel;
    private final Choreographer clock = Choreographer.getInstance();
    private final Choreographer.FrameCallback frame = this::update;
    private final Stream<HandTrackingData> hands = new Stream<>(new HandTrackingProvider(),
            HandTrackingData::getTimestamp$tracking_release);
    private final Stream<HMDTrackingData> head;
    private final Stream<EyeTrackingData> eyes;
    private final Wrist left, right;
    private boolean running, closed;
    private long nextClick;
    private int lastVisible = -1;

    // Kotlin emits both void and fluent setters with identical Java arguments.
    private final Method position = TransformComponent.class.getMethod("setPosition", Vector3.class);
    private final Method rotation = TransformComponent.class.getMethod("setQuaternion", Quat.class);
    private final Method scale = TransformComponent.class.getMethod("setScaleVector", Vector3.class);

    WristButtons(HorizonStage activity, SpatialView view, HMDTrackingProvider tracking,
                 EyeTrackingProvider gaze, Consumer<Boolean> openPanel) throws Exception {
        this.activity = activity;
        this.openPanel = openPanel;
        head = new Stream<>(tracking, HMDTrackingData::getTimestamp$tracking_release);
        eyes = new Stream<>(gaze, EyeTrackingData::getTimestamp);
        left = new Wrist();
        right = new Wrist();
        try {
            left.attach(view);
            right.attach(view);
        } catch (Exception e) {
            close();
            throw e;
        }
    }

    void start() {
        if (closed || running || activity.isFinishing() || activity.isDestroyed()) return;
        try {
            // The renderer owns HMD and eye tracking. Only start our hand stream.
            head.reset();
            eyes.reset();
            hands.reset();
            Log.i(TAG, "hand tracking=" + hands.provider.start());
            running = true;
            clock.postFrameCallback(frame);
        } catch (RuntimeException e) {
            Log.w(TAG, "Tracking unavailable", e);
            stop();
        }
    }

    void stop() {
        if (!running) return;
        running = false;
        clock.removeFrameCallback(frame);
        try {
            hands.provider.stop();
        } catch (RuntimeException e) {
            Log.w(TAG, "Tracking stop failed", e);
        }
        left.hide();
        right.hide();
    }

    void close() {
        if (closed) return;
        closed = true;
        stop();
        left.entity.destroy(true);
        right.entity.destroy(true);
    }

    private boolean active() {
        return running && activity.controlsFocused() && !activity.isFinishing() && !activity.isDestroyed();
    }

    private void activate(Wrist target, boolean apps, boolean pinch) {
        long now = SystemClock.elapsedRealtime();
        if (!target.visible || !active() || now < nextClick) return;
        // PICO may also deliver a click on release of the same pinch.
        nextClick = now + 400;
        if (pinch) target.suppressClick = true;
        Log.i(TAG, (apps ? "apps" : "environment") + (pinch ? " pinch" : " click"));
        openPanel.accept(apps);
    }

    private void update(long frameTimeNanos) {
        if (!running) return;
        try {
            long now = SystemClock.elapsedRealtime();
            HandTrackingData data = hands.read(now, 250);
            HMDTrackingData hmd = head.read(now, 250);
            HMDPose pose = hmd == null ? null : hmd.getHmdPose();
            if (!active() || data == null || pose == null || !pose.getPosition().isFinite()
                    || !valid(pose.getRotation())) {
                left.hide();
                right.hide();
            } else {
                EyeTrackingData eye = eyes.read(now, 55);
                Quat gaze = eye == null ? null : eye.getEyePose().getRotation();
                Quat inverse = pose.getRotation().conjugate();
                Vector3 ray = valid(gaze) ? inverse.rotateVector(gaze.rotateVector(LOOK)) : null;
                left.locate(data.getLeft(), pose, inverse);
                right.locate(data.getRight(), pose, inverse);
                boolean pinchLeft = left.pressed(data.getLeftPinch());
                boolean pinchRight = right.pressed(data.getRightPinch());
                // Keep both pinch streams active, but only the first raised wrist owns UI.
                Wrist owner = right.visible && right.center != null ? right
                        : left.center != null ? left : right.center != null ? right : null;
                if (owner != left) left.center = left.localCenter = null;
                if (owner != right) right.center = right.localCenter = null;
                float a = left.hit(ray), b = right.hit(ray);
                Wrist target = Float.isFinite(a) && a <= b ? left : Float.isFinite(b) ? right : null;
                boolean confirm = pinchLeft || pinchRight;
                if (target == null && ray == null) {
                    // Without eye tracking, point at the other wrist and pinch with the pointing hand.
                    if (left.aimedAt(data.getRightAim(), inverse)) {
                        target = left;
                        confirm = pinchRight;
                    } else if (right.aimedAt(data.getLeftAim(), inverse)) {
                        target = right;
                        confirm = pinchLeft;
                    }
                }
                left.show(pose, target);
                right.show(pose, target);
                if (confirm && target != null) activate(target, target.apps, true);
                else if (confirm && owner != null) {
                    int hover = owner.pair.getHovered();
                    if (hover >= 0) activate(owner, hover == 1, true);
                }
                if (!left.held && !right.held) {
                    left.release(now);
                    right.release(now);
                }
            }
            int visible = (left.visible ? 1 : 0) | (right.visible ? 2 : 0);
            if (visible != lastVisible) {
                Log.d(TAG, "visible=" + visible + " hands=" + hands.provider.getState() + " focus=" + active());
                lastVisible = visible;
            }
            clock.postFrameCallback(frame);
        } catch (Exception e) {
            Log.w(TAG, "Wrist tracking interrupted", e);
            stop();
        }
    }

    private static boolean valid(Quat q) {
        return q != null && q.isFinite() && q.length() > .5f;
    }

    private final class Wrist {
        final Entity entity = new Entity();
        final Home.WristPair pair;
        final TransformComponent transform = entity.getComponents().get(TransformComponent.class);
        final float size = ManifestContainerSizeKt.convertMetersToPxGlobal(1f) * WIDTH / 240f;
        Vector3 center, localCenter, thumb, index;
        boolean apps, visible, armed, held, suppressClick;

        Wrist() {
            pair = new Home.WristPair(activity, tab -> {
                if (!suppressClick) activate(this, tab, false);
            });
        }

        void attach(SpatialView view) {
            AttachmentPanelComponent panel = new AttachmentPanelComponent(
                    activity, CELL_WIDTH, CELL_HEIGHT * 2, AttachmentPanelComponent.Alignment.CENTER);
            panel.setContent(pair.getRoot());
            entity.setEnabled(false);
            entity.getComponents().set(AttachmentPanelComponent.class, panel);
            view.addEntity(entity);
        }

        void locate(HandPose hand, HMDPose pose, Quat inverse) {
            center = localCenter = thumb = index = null;
            if (hand == null) return;
            Vector3 wrist = null;
            for (HandJoint joint : hand.getHandJoints()) {
                if (joint.getIndex() == HandJoint.Index.THUMB_TIP) thumb = joint.getPosition();
                if (joint.getIndex() == HandJoint.Index.INDEX_TIP) index = joint.getPosition();
                if (joint.getIndex() != HandJoint.Index.WRIST) continue;
                Vector3 p = joint.getPosition();
                if (!p.isFinite()) continue;
                Vector3 local = inverse.rotateVector(p.minus(pose.getPosition()));
                if (local.getZ() > -.10f) continue;
                wrist = local;
            }
            if (wrist == null || wrist.getY() < -(visible ? .70f : .62f)) return;
            // Anchor the bottom row just above the wrist, independent of finger motion.
            localCenter = wrist.plus(new Vector3(0, .045f + OFFSET, 0));
            center = pose.getPosition().plus(pose.getRotation().rotateVector(localCenter));
        }

        float hit(Vector3 ray) {
            if (localCenter == null || ray == null || ray.getZ() >= -.1f) return Float.POSITIVE_INFINITY;
            return intersect(localCenter, ray);
        }

        boolean aimedAt(HandAim aim, Quat inverse) {
            if (center == null || aim == null || !aim.isReady() || !valid(aim.getAimPose().getRotation())) return false;
            Vector3 local = inverse.rotateVector(center.minus(aim.getAimPose().getPosition()));
            Vector3 ray = inverse.rotateVector(aim.getAimPose().getRotation().rotateVector(LOOK));
            return Math.abs(ray.getZ()) > .1f && Float.isFinite(intersect(local, ray));
        }

        float intersect(Vector3 local, Vector3 ray) {
            float t = local.getZ() / ray.getZ();
            float x = local.getX() - t * ray.getX(), y = local.getY() - t * ray.getY();
            // y is the panel center minus the ray intersection in head space.
            apps = y > 0;
            y = Math.abs(y) - OFFSET;
            // Distance to the capsule's center segment, including gaze tolerance.
            float dx = Math.max(0, Math.abs(x) - (WIDTH - HEIGHT) / 2);
            float radius = HEIGHT / 2 + MARGIN;
            if (t > .05f && dx * dx + y * y < radius * radius)
                return x * x + y * y;
            return Float.POSITIVE_INFINITY;
        }

        boolean pressed(HandPinch pinch) {
            float strength;
            if (pinch != null && pinch.isReady()) {
                strength = pinch.getPinchValue();
            } else if (thumb != null && index != null && thumb.isFinite() && index.isFinite()) {
                // Same open/release distances as the OpenXR controls.
                float gap = thumb.minus(index).length();
                strength = gap > .038f ? 0 : gap < .023f ? 1 : .5f;
            } else {
                armed = held = false;
                return false;
            }
            if (strength <= .30f) { armed = true; held = false; }
            if (!armed || !(strength >= .75f)) return false;
            armed = false;
            held = true;
            return true;
        }

        void release(long now) {
            if (!suppressClick) return;
            suppressClick = false;
            nextClick = Math.max(nextClick, now + 180);
        }

        void show(HMDPose pose, Wrist focused) throws ReflectiveOperationException {
            if (center == null) {
                hidePanel();
                return;
            }
            // Tracking is global, whereas TransformComponent is relative to the SpatialView root.
            Transform local = new Transform(center, pose.getRotation(), new Vector3(size, size, size));
            Entity parent = entity.getParent();
            if (parent != null) local = parent.convertTransformFrom(local, null);
            position.invoke(transform, local.getPosition());
            rotation.invoke(transform, local.getQuaternion());
            scale.invoke(transform, local.getScale());
            pair.setGaze(focused == this ? (apps ? 1 : 0) : -1);
            if (!visible) entity.setEnabled(true);
            visible = true;
        }

        void hide() {
            armed = held = false;
            hidePanel();
        }

        void hidePanel() {
            suppressClick = false;
            if (!visible) return;
            visible = false;
            pair.setGaze(-1);
            entity.setEnabled(false);
        }
    }

    // stop() does not clear latestData. Require a new sample after resume and
    // expire frozen streams independently, including when the SDK enters PENDING.
    private static final class Stream<T> {
        final DataProvider<T> provider;
        final ToLongFunction<T> timestamp;
        T previous;
        long last;
        long changed;

        Stream(DataProvider<T> provider, ToLongFunction<T> timestamp) {
            this.provider = provider;
            this.timestamp = timestamp;
        }

        void reset() {
            previous = provider.getLatestData();
            last = previous == null ? Long.MIN_VALUE : timestamp.applyAsLong(previous);
            changed = -1;
        }

        T read(long now, long maxAge) {
            if (provider.getState() != DataProvider.State.STARTED) {
                changed = -1;
                return null;
            }
            T sample = provider.getLatestData();
            if (sample == null) return null;
            long stamp = timestamp.applyAsLong(sample);
            if (stamp != last || (stamp == 0 && sample != previous)) {
                previous = sample;
                last = stamp;
                changed = now;
            }
            return changed >= 0 && now - changed < maxAge ? sample : null;
        }
    }
}
