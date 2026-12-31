package local.pico.horizon

import android.content.ActivityNotFoundException
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.ResolveInfo
import android.graphics.BitmapFactory
import android.util.Log
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsHoveredAsState
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.scale
import androidx.compose.ui.graphics.*
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.*
import androidx.core.graphics.drawable.toBitmap
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.lifecycle.setViewTreeViewModelStoreOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner
import com.pico.spatial.ui.design.PicoTheme
import com.pico.spatial.ui.foundation.hover.spatialHoverEffect
import com.pico.spatial.ui.foundation.hover.spatialHoverEffectGroup
import java.util.function.Consumer
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext

internal object Home {
    @JvmField val names = arrayOf("Jaguar", "Beluga", "Ibis", "Mole", "Yak", "Hippo",
        "Lobster", "Moose", "Jellyfish", "Wolf", "Starfish")
    private val titles = listOf("Joshua Tree", "Bora Bora", "Thórsmörk", "Mount Hood", "Yosemite",
        "Haleakalā", "Lake Vrangla", "The Moon", "Jupiter", "White Sands", "Cinema")
    private val chinese = listOf("约书亚树国家公园", "波拉波拉岛", "索尔斯莫克山谷", "胡德山", "优胜美地",
        "哈雷阿卡拉火山", "弗朗格拉湖", "月球", "木星", "白沙国家公园", "电影院")
    private val gold = Color(0xffffdfac)
    private val ink = Color(0xff14222f)
    private val slate = Color(0xff314655)

    @Composable private fun Label(text: String, size: Int, color: Color = Color.White) {
        BasicText(text, style = TextStyle(color = color, fontSize = size.sp, fontWeight = FontWeight.Medium),
            maxLines = 1, overflow = TextOverflow.Ellipsis)
    }

    // The compositor and Compose must clip to the same shape. Only the rounded
    // tint layer changes opacity; the label and hit target never disappear.
    @Composable private fun Target(
        modifier: Modifier, description: String, radius: Dp, fill: Color,
        click: () -> Unit, zoom: Float = 1f, enabled: Boolean = true,
        tracked: Boolean = false, hover: ((Boolean) -> Unit)? = null,
        content: @Composable BoxScope.() -> Unit
    ) {
        val shape = RoundedCornerShape(radius)
        val source = remember { MutableInteractionSource() }
        val pressed by source.collectIsPressedAsState()
        val hovered by source.collectIsHoveredAsState()
        if (hover != null) LaunchedEffect(hovered) { hover(hovered) }
        val active = tracked || hovered || pressed
        Box(modifier
            .semantics { contentDescription = description }
            .spatialHoverEffectGroup()
            .spatialHoverEffect { state ->
                clipShape(shape, state.size)
                scale(if (!active && enabled && state.isActive) zoom else 1f)
            }
            .scale(if (active) zoom else 1f)
            .clip(shape)
            .background(fill)
            .clickable(source, indication = null, enabled = enabled, role = Role.Button, onClick = click),
            contentAlignment = Alignment.Center
        ) {
            content()
            if (enabled) {
                Box(Modifier.matchParentSize().spatialHoverEffect { state ->
                    clipShape(shape, state.size)
                    alpha(if (state.isActive || active) 1f else 0f)
                }.background(Color(0x44b8bcc0), shape))
            }
        }
    }

    class WristPair(activity: ComponentActivity, click: Consumer<Boolean>) {
        var gaze by mutableIntStateOf(-1)
        var hovered = -1
            private set
        val root = ComposeView(activity).apply {
            // Attachment panels have their own ViewRoot, outside the activity's decor.
            setViewTreeLifecycleOwner(activity)
            setViewTreeViewModelStoreOwner(activity)
            setViewTreeSavedStateRegistryOwner(activity)
            setContent {
                PicoTheme {
                    // The tracking ray and attachment size are in texture pixels.
                    CompositionLocalProvider(LocalDensity provides Density(1f)) {
                        Column(Modifier.fillMaxSize()) {
                            listOf("环境", "应用").forEachIndexed { index, text ->
                                val selected = gaze == index
                                Target(Modifier.weight(1f).fillMaxWidth().padding(36.dp), text,
                                    56.dp, if (selected) Color(0xff949494) else gold,
                                    { click.accept(index == 1) }, zoom = 1.22f, tracked = selected,
                                    hover = { if (it) hovered = index else if (hovered == index) hovered = -1 }
                                ) { Label(text, 58, ink) }
                            }
                        }
                    }
                }
            }
        }
    }

    class Panel(
        activity: ComponentActivity, apps: Boolean, initialLevel: Int, select: Consumer<String>,
        minimize: Runnable, dismiss: Runnable
    ) {
        var level by mutableIntStateOf(initialLevel)
        var showingApps by mutableStateOf(apps)
        val root = ComposeView(activity).apply {
            setContent {
                PicoTheme {
                    Column(Modifier.fillMaxSize().background(Brush.verticalGradient(
                        listOf(Color(0xff192c3a), Color(0xff0c151e)))).padding(12.dp, 8.dp)) {
                        Row(Modifier.fillMaxWidth().height(52.dp).padding(horizontal = 6.dp),
                            verticalAlignment = Alignment.CenterVertically) {
                            Box(Modifier.width(186.dp)) { Label("远景   HORIZON", 20, gold) }
                            Row(Modifier.background(Color(0xff0d1923), RoundedCornerShape(24.dp)).padding(4.dp)) {
                                listOf("环境", "应用").forEachIndexed { index, text ->
                                    val selected = showingApps == (index == 1)
                                    Target(Modifier.size(86.dp, 40.dp), text, 20.dp,
                                        if (selected) gold else Color.Transparent,
                                        { showingApps = index == 1 }, 1.1f) {
                                        Label(text, 16, if (selected) ink else Color.White)
                                    }
                                }
                            }
                            Spacer(Modifier.weight(1f))
                            if (!showingApps) Immersion(level)
                            Target(Modifier.size(48.dp, 44.dp), "最小化控制面板", 20.dp,
                                Color.Transparent, minimize::run, 1.1f) { Label("−", 24) }
                            Target(Modifier.size(48.dp, 44.dp), "关闭控制面板", 20.dp,
                                Color.Transparent, dismiss::run, 1.1f) { Label("×", 24) }
                        }
                        if (showingApps) Apps() else {
                            for (row in names.indices step 4) {
                                Row(Modifier.weight(1f)) {
                                    for (i in row until row + 4) {
                                        val cell = Modifier.weight(1f).fillMaxHeight().padding(6.dp)
                                        if (i < names.size) Scene(i, cell, select) else Spacer(cell)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    @Composable private fun Immersion(level: Int) {
        Label("沉浸度  $level%", 14, Color(0xffc8d8e2))
        val fraction = level.coerceIn(0, 100) / 100f
        Box(Modifier.padding(horizontal = 20.dp).width(208.dp).height(42.dp)
            .semantics { contentDescription = "转动系统旋钮调节沉浸度" }, contentAlignment = Alignment.CenterStart) {
            Box(Modifier.fillMaxWidth().height(4.dp).background(slate))
            Box(Modifier.fillMaxWidth(fraction).height(4.dp).background(gold))
            Box(Modifier.offset(x = 196.dp * fraction).size(12.dp).background(gold, RoundedCornerShape(6.dp)))
        }
    }

    @Composable private fun Scene(i: Int, modifier: Modifier, select: Consumer<String>) {
        val context = LocalContext.current
        val key = names[i]
        val pack = remember(key) { Downloads.find(context, key) }
        val night = remember(key) { pack?.night ?: (context.assets.list("maps/$key")?.contains("Night.ktx") == true) }
        var ready by remember(key) { mutableStateOf(Downloads.ready(context, key)) }
        var status by remember(key) { mutableStateOf(Downloads.progress(key)) }
        val busy = status?.let { !it.startsWith("重试") } == true
        LaunchedEffect(key, busy) {
            while (!ready && busy) {
                delay(350)
                status = Downloads.progress(key)
                ready = Downloads.ready(context, key)
                if (status == null || status!!.startsWith("重试")) break
            }
        }
        val day = "maps/$key/" + if (key == "Starfish") "Day.ktx" else "Sky.ktx"
        val description = "${titles[i]} ${chinese[i]}"
        val open = {
            if (ready) select.accept(day) else if (pack != null && !busy) {
                Downloads.start(context, pack)
                status = Downloads.progress(key)
            }
        }
        val preview = remember(key) {
            runCatching { context.assets.open("ui/$key.jpg").use { BitmapFactory.decodeStream(it)?.asImageBitmap() } }
                .onFailure { Log.w("Horizon", "thumbnail $key", it) }.getOrNull()
        }
        val gray = remember { ColorFilter.colorMatrix(ColorMatrix().apply { setToSaturation(0f) }) }
        Column(modifier.background(Color(0xff20303c), RoundedCornerShape(16.dp))) {
            Target(Modifier.fillMaxWidth().weight(1f), "$description 白天", 16.dp, Color.Transparent, open,
                enabled = !busy) {
                if (preview != null) Image(preview, null, Modifier.matchParentSize(),
                    contentScale = ContentScale.Crop, alpha = if (ready) 1f else .62f, colorFilter = if (ready) null else gray)
                Column(Modifier.matchParentSize().background(Brush.verticalGradient(listOf(
                    Color.Transparent, Color(0x4408121c), Color(0xee08121c)))).padding(8.dp, 5.dp),
                    verticalArrangement = Arrangement.Bottom) {
                    Label(titles[i], 16)
                    Label(chinese[i], 13, Color(0xffdeedf7))
                }
                if (!ready) Box(Modifier.align(Alignment.TopEnd).padding(7.dp).size(36.dp)
                    .background(Color(0xe5122638), RoundedCornerShape(18.dp)), Alignment.Center) { Label("↓", 24) }
            }
            Row(Modifier.fillMaxWidth().padding(8.dp, 5.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                val button = Modifier.weight(1f).height(40.dp)
                if (ready) {
                    Target(button, "$description 白天", 11.dp, gold, open) { Label("白天", 14, ink) }
                    if (night) Target(button, "$description 夜间", 11.dp, slate,
                        { select.accept("maps/$key/Night.ktx") }) { Label("夜间", 14) }
                } else if (pack != null) {
                    val text = status ?: "下载  ·  ${Math.round(pack.total / 1048576.0)} MB"
                    Target(button, "$description $text", 11.dp, slate, open, enabled = !busy) { Label(text, 14) }
                }
            }
        }
    }

    private data class App(val component: ComponentName, val name: String, val icon: ImageBitmap?)

    private fun listApps(context: Context): List<App> {
        val pm = context.packageManager
        val query = Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER)
        return pm.queryIntentActivities(query, 0).filter {
            val info = it.activityInfo
            info.enabled && info.exported && info.packageName != context.packageName &&
                (info.permission == null || context.checkSelfPermission(info.permission) == PackageManager.PERMISSION_GRANTED)
        }.sortedWith(ResolveInfo.DisplayNameComparator(pm)).map {
            App(ComponentName(it.activityInfo.packageName, it.activityInfo.name), it.loadLabel(pm).toString(),
                it.loadIcon(pm)?.toBitmap(112, 112)?.asImageBitmap())
        }
    }

    @Composable private fun Apps() {
        val context = LocalContext.current
        var message by remember { mutableStateOf("正在读取应用…") }
        var apps by remember { mutableStateOf(emptyList<App>()) }
        LaunchedEffect(context) {
            try {
                apps = withContext(Dispatchers.IO) { listApps(context) }
                message = "没有可打开的应用"
            } catch (error: RuntimeException) {
                if (error is kotlinx.coroutines.CancellationException) throw error
                Log.w("Horizon", "App list unavailable", error)
                message = "无法读取应用列表"
            }
        }
        if (apps.isEmpty()) {
            Box(Modifier.fillMaxSize(), Alignment.Center) { Label(message, 16) }
            return
        }
        LazyVerticalGrid(GridCells.Fixed(6), contentPadding = PaddingValues(6.dp),
            horizontalArrangement = Arrangement.spacedBy(12.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            items(apps) { app ->
                Target(Modifier.height(120.dp), app.name, 18.dp, Color(0xff1c2c39), {
                    try {
                        context.startActivity(Intent.makeMainActivity(app.component).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                    } catch (error: RuntimeException) {
                        if (error !is ActivityNotFoundException && error !is SecurityException) throw error
                        Toast.makeText(context, "无法打开该应用", Toast.LENGTH_SHORT).show()
                    }
                }) {
                    Column(Modifier.padding(8.dp), horizontalAlignment = Alignment.CenterHorizontally,
                        verticalArrangement = Arrangement.spacedBy(10.dp)) {
                        app.icon?.let { Image(it, null, Modifier.size(56.dp)) }
                        Label(app.name, 15)
                    }
                }
            }
        }
    }
}
