package io.github.carlosns.c6clock

import android.Manifest
import android.app.AlertDialog
import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.companion.AssociationInfo
import android.companion.AssociationRequest
import android.companion.BluetoothLeDeviceFilter
import android.companion.CompanionDeviceManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.IntentSender
import android.net.Uri
import android.os.Build
import android.os.Bundle
import java.io.File
import android.os.ParcelUuid
import android.os.PowerManager
import android.provider.Settings
import android.util.Log
import android.webkit.JavascriptInterface
import android.webkit.JsResult
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.view.WindowManager
import android.webkit.WebViewClient
import android.widget.FrameLayout
import androidx.activity.ComponentActivity
import androidx.activity.result.IntentSenderRequest
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.lifecycle.lifecycleScope
import androidx.webkit.WebViewAssetLoader
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeout
import org.json.JSONObject
import java.util.concurrent.Executor

/**
 * The app is the clock's own control page (src/index.html) in a WebView. Kotlin owns what a page
 * cannot do: pairing through the Companion Device Manager, the Bluetooth link and the background
 * sync. The page reaches it through window.ClockBridge (see AndroidLink in src/transport.js).
 */
@SuppressLint("MissingPermission")  // every Bluetooth call is behind Perms.canConnect
class MainActivity : ComponentActivity() {
    private lateinit var web: WebView
    private lateinit var store: Store
    private var pageReady = false
    private val link get() = Live.link?.takeIf { it.ready }
    private val onClockMessage: (String) -> Unit = { s -> js("clockMessage", JSONObject.quote(s)) }
    private val onClockState: (Boolean) -> Unit = { up -> js("clockState", up.toString()) }

    private val micPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok ->
        // Refused twice, Android stops asking: the app's own settings page is the only way left
        if (!ok && !shouldShowRequestPermissionRationale(android.Manifest.permission.RECORD_AUDIO))
            startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:$packageName")))
        if (ok) LinkService.mic(this)
        js("voicePermission", ok.toString())
    }
    private val locPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok ->
        if (!ok && !shouldShowRequestPermissionRationale(android.Manifest.permission.ACCESS_COARSE_LOCATION))
            startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:$packageName")))
        Place.setEnabled(this, ok)
        if (ok) { LinkService.mic(this); Bridge().syncNow() }
        js("placePermission", ok.toString())
    }
    private var fileCallback: android.webkit.ValueCallback<Array<Uri>>? = null
    private val pickImage = registerForActivityResult(ActivityResultContracts.GetContent()) { uri ->
        fileCallback?.onReceiveValue(uri?.let { arrayOf(it) })
        fileCallback = null
    }
    private val btEnable = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        if (Live.bluetoothOn(this)) LinkService.reconnect(this)
    }
    private var pickAfterPermission = false
    private val permissions = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        connectIfPaired()
        if (pickAfterPermission) {  // "Find the watch" asked for Nearby devices first
            pickAfterPermission = false
            if (Perms.canConnect(this)) pick()
            else js("clockPickFailed", JSONObject.quote("Sin el permiso de Dispositivos cercanos, la app no puede hablar con el reloj"))
        }
    }
    private val notifPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ok ->
        // Refused twice, Android stops asking: the app's notification settings are the only way left
        if (!ok && Build.VERSION.SDK_INT >= 33 && !shouldShowRequestPermissionRationale(Manifest.permission.POST_NOTIFICATIONS))
            openNotificationSettings()
    }
    private val chooser = registerForActivityResult(ActivityResultContracts.StartIntentSenderForResult()) { r ->
        val address = if (r.resultCode == RESULT_OK) associatedAddress(r.data) else null
        if (address == null) js("clockPickFailed", JSONObject.quote("No elegiste ningún reloj")) else paired(address)
    }

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        store = Store(this)
        // /mis/<id>/...: the custom faces kept on the phone (CustomFaces), for the page's editor and list
        val assets = WebViewAssetLoader.Builder().addPathHandler("/assets/", WebViewAssetLoader.AssetsPathHandler(this))
            .addPathHandler("/mis/", WebViewAssetLoader.InternalStoragePathHandler(this, CustomFaces.dir(this))).build()
        web = WebView(this).apply {
            setBackgroundColor(0xFF14102C.toInt())
            settings.javaScriptEnabled = true
            settings.domStorageEnabled = true
            webChromeClient = object : WebChromeClient() {
                // confirm() as a native dialog, without the "the page at https://appassets… says" header;
                // the page's ask() sends {title, body, ok}
                // <input type=file> in the page (the custom face editor): the phone's own picker
                override fun onShowFileChooser(view: WebView, cb: android.webkit.ValueCallback<Array<Uri>>, p: FileChooserParams): Boolean {
                    fileCallback?.onReceiveValue(null)
                    fileCallback = cb
                    runCatching { pickImage.launch("image/*") }.onFailure { fileCallback = null; cb.onReceiveValue(null) }
                    return true
                }

                override fun onJsConfirm(view: WebView, url: String, message: String, result: JsResult): Boolean {
                    val q = runCatching { JSONObject(message) }.getOrNull()
                    AlertDialog.Builder(this@MainActivity, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                        .setTitle(q?.optString("title")?.ifEmpty { null })
                        .setMessage(q?.optString("body") ?: message)
                        .setPositiveButton(q?.optString("ok")?.ifEmpty { null } ?: "Aceptar") { _, _ -> result.confirm() }
                        .setNegativeButton(q?.optString("cancel")?.ifEmpty { null } ?: "Cancelar") { _, _ -> result.cancel() }
                        .setOnCancelListener { result.cancel() }
                        .show()
                    return true
                }
            }
            webViewClient = object : WebViewClient() {
                override fun shouldInterceptRequest(view: WebView, req: WebResourceRequest): WebResourceResponse? =
                    assets.shouldInterceptRequest(req.url)
            }
            addJavascriptInterface(Bridge(), "ClockBridge")
        }
        // Android 15 draws apps under the status and navigation bars: keep the page clear of them.
        // The padding goes on a frame around the WebView (a WebView's own padding doesn't move its content)
        val frame = FrameLayout(this).apply { setBackgroundColor(0xFF14102C.toInt()); addView(web) }
        ViewCompat.setOnApplyWindowInsetsListener(frame) { v, insets ->
            val b = insets.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
            v.setPadding(b.left, b.top, b.right, b.bottom)
            WindowInsetsCompat.CONSUMED
        }
        setContentView(frame)
        web.loadUrl("https://appassets.androidplatform.net/assets/web/index.html")
        // The page has sections (#esferas, #ajustes…): the back button walks back through them first
        onBackPressedDispatcher.addCallback(this, object : androidx.activity.OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
                if (web.canGoBack()) web.goBack() else { isEnabled = false; onBackPressedDispatcher.onBackPressed(); isEnabled = true }
            }
        })
        // A paired app asks for what it is missing at once (as before the first-run guide); a new one
        // asks in context: Bluetooth when it looks for the watch, notifications in the guide
        val wanted = if (store.address == null) emptyList() else buildList {
            if (Build.VERSION.SDK_INT >= 31) { add(Manifest.permission.BLUETOOTH_CONNECT); add(Manifest.permission.BLUETOOTH_SCAN) }
            if (Build.VERSION.SDK_INT >= 33) add(Manifest.permission.POST_NOTIFICATIONS)
        }.filter { ContextCompat.checkSelfPermission(this, it) != android.content.pm.PackageManager.PERMISSION_GRANTED }
        if (wanted.isNotEmpty()) permissions.launch(wanted.toTypedArray())
        store.address?.let {
            SyncWorker.schedule(this)
            Presence.observe(this, it)  // also for apps paired before presence existed (0.1.0)
        }
        syncIfAsked(intent)
    }

    // For the tests: adb shell am start -n io.github.carlosns.c6clock/.MainActivity --ez sync true
    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        syncIfAsked(intent)
    }

    private fun syncIfAsked(i: Intent?) {
        // For the tests: read updates from the PC (adb reverse); never from any other host
        i?.getStringExtra("manifest")?.takeIf { it.startsWith("http://127.0.0.1:") }?.let { Firmware.manifestUrl = it }
        if (i?.getBooleanExtra("sync", false) == true) SyncWorker.runNow(this)
        // For the tests: recognize a 16 kHz mono WAV from the app's own files folder, at real speed
        if (i?.getBooleanExtra("voiceinfo", false) == true) VoiceSession.logSupport(this, i.getBooleanExtra("voicedl", false))
        i?.getStringExtra("voicewav")?.let { name -> voiceTest(name, i.getStringExtra("voicelang") ?: "es-ES") }
    }

    private fun voiceTest(name: String, lang: String) {
        if (!Voice.allowed(this)) { micPermission.launch(android.Manifest.permission.RECORD_AUDIO); return }
        val f = java.io.File(getExternalFilesDir(null), name.substringAfterLast('/'))
        val pcm = runCatching { f.readBytes().copyOfRange(44, f.length().toInt()) }.getOrNull() ?: run { Log.w(TAG, "no $f"); return }
        lifecycleScope.launch {
          kotlinx.coroutines.delay(i_delay)
          val s = VoiceSession(this@MainActivity, lang) { texts, err -> Log.i(TAG, "voice test: $texts $err") }
          if (!s.start()) { Log.w(TAG, "voice test: not available"); return@launch }
          withContext(Dispatchers.IO) {
            var o = 0
            while (o < pcm.size) {
                val n = minOf(640, pcm.size - o)
                s.feed(pcm.copyOfRange(o, o + n))
                o += n
                kotlinx.coroutines.delay(20)
            }
            s.end()
          }
        }
    }
    private var i_delay = 1500L

    // The link itself lives in LinkService and stays up with the app closed; on screen it only runs
    // at a quicker interval and the page listens to it
    override fun onStart() {
        super.onStart()
        Live.visible = true
        Live.listen(onClockMessage, onClockState)
        Live.link?.priority(true)
        connectIfPaired()
        LinkService.mic(this)  // on screen: the one moment Android lets it add the microphone
        Phone.ensureBound(this)  // music and calls: Android may have dropped the listener
    }

    override fun onStop() {
        super.onStop()
        Live.visible = false
        Live.unlisten(onClockMessage, onClockState)
        Live.link?.priority(false)
    }

    /** Makes sure the permanent link is running (it connects and reconnects by itself). */
    private fun connectIfPaired() {
        if (store.address == null || !pageReady || !Perms.canConnect(this)) return
        js("clockState", (link != null).toString())
        LinkService.start(this)
        LinkService.mic(this)
    }

    /** Lets the app read the music and call notifications (the system's own screen). */
    private fun allowPhone() {
        val ask: () -> Unit = {
            val cdm = getSystemService(CompanionDeviceManager::class.java)
            runCatching { cdm.requestNotificationAccess(android.content.ComponentName(this, PhoneWatch::class.java)) }
                .onFailure { startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS)) }
            Unit
        }
        // Android 13+ blocks notification access for apps installed outside a store ("restricted
        // settings") until the user allows it in the app's own page: say how, and offer both screens
        if (Build.VERSION.SDK_INT < 33) return ask()
        AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
            .setTitle("Música y llamadas en el reloj")
            .setMessage(
                "Android protege este permiso en las apps instaladas fuera de Google Play. Si al activarlo dice " +
                    "«Se ha denegado el acceso», primero:\n\n1. Pulsa «Ajustes de Marea».\n2. Arriba a la derecha, " +
                    "toca ⋮ → «Permitir ajustes restringidos» y confírmalo.\n3. Vuelve aquí y pulsa «Activar».",
            )
            .setPositiveButton("Activar") { _, _ -> ask() }
            .setNeutralButton("Ajustes de Marea") { _, _ ->
                startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:$packageName")))
            }
            .setNegativeButton("Cancelar", null)
            .show()
    }

    /** Calls window.fn(arg) in the page; from any thread (the WebView only accepts the main one). */
    private fun js(fn: String, arg: String) = runOnUiThread {
        if (pageReady) web.evaluateJavascript("window.$fn&&$fn($arg)", null)
    }

    // ---- pairing: the system's companion chooser, then the Bluetooth bond (code on the clock) ----

    private fun pick() {
        if (!Perms.canConnect(this)) {  // Nearby devices first, then back here
            pickAfterPermission = true
            permissions.launch(arrayOf(Manifest.permission.BLUETOOTH_CONNECT, Manifest.permission.BLUETOOTH_SCAN))
            return
        }
        val filter = BluetoothLeDeviceFilter.Builder()
            .setScanFilter(ScanFilter.Builder().setServiceUuid(ParcelUuid(Protocol.SERVICE)).build())
            .build()
        val req = AssociationRequest.Builder().addDeviceFilter(filter).setSingleDevice(false).build()
        val cdm = getSystemService(CompanionDeviceManager::class.java)
        val cb = object : CompanionDeviceManager.Callback() {
            override fun onAssociationPending(sender: IntentSender) = chooser.launch(IntentSenderRequest.Builder(sender).build())
            @Deprecated("Android 12 and older")
            override fun onDeviceFound(sender: IntentSender) = chooser.launch(IntentSenderRequest.Builder(sender).build())
            override fun onFailure(error: CharSequence?) {
                js("clockPickFailed", JSONObject.quote("No se encontró ningún reloj (${error ?: "?"})"))
            }
        }
        if (Build.VERSION.SDK_INT >= 33) cdm.associate(req, Executor { it.run() }, cb)
        else @Suppress("DEPRECATION") cdm.associate(req, cb, null)
    }

    private fun associatedAddress(data: Intent?): String? {
        if (data == null) return null
        if (Build.VERSION.SDK_INT >= 33) {
            data.getParcelableExtra(CompanionDeviceManager.EXTRA_ASSOCIATION, AssociationInfo::class.java)
                ?.deviceMacAddress?.toString()?.uppercase()?.let { return it }
        }
        @Suppress("DEPRECATION")
        return when (val d = data.getParcelableExtra<android.os.Parcelable>(CompanionDeviceManager.EXTRA_DEVICE)) {
            is ScanResult -> d.device.address
            is BluetoothDevice -> d.address
            else -> null
        }
    }

    private fun paired(address: String) {
        lifecycleScope.launch {
            try {
                bond(address)
                store.address = address
                SyncWorker.schedule(this@MainActivity)
                Presence.observe(this@MainActivity, address)
                LinkService.stop(this@MainActivity)  // a link to another clock, if any
                delay(500)
                connectIfPaired()
            } catch (e: Exception) {
                js("clockPickFailed", JSONObject.quote(e.message ?: "No se pudo emparejar"))
            }
        }
    }

    /** Android asks for the 6-digit code the clock shows; waits until the bond exists. */
    private suspend fun bond(address: String) {
        val dev = getSystemService(BluetoothManager::class.java).adapter.getRemoteDevice(address)
        if (dev.bondState == BluetoothDevice.BOND_BONDED) return
        val done = CompletableDeferred<Int>()
        val rx = object : BroadcastReceiver() {
            override fun onReceive(c: Context, i: Intent) {
                @Suppress("DEPRECATION")
                val d = i.getParcelableExtra<BluetoothDevice>(BluetoothDevice.EXTRA_DEVICE)
                if (d?.address != address) return
                val s = i.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, BluetoothDevice.BOND_NONE)
                if (s != BluetoothDevice.BOND_BONDING) done.complete(s)
            }
        }
        ContextCompat.registerReceiver(this, rx, IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED), ContextCompat.RECEIVER_EXPORTED)
        try {
            check(dev.createBond()) { "El móvil no pudo empezar el emparejamiento" }
            val s = withTimeout(90_000) { done.await() }
            check(s == BluetoothDevice.BOND_BONDED) { "No se emparejó: clave incorrecta o pasaron los 30 s. Vuelve a pulsar Buscar el reloj" }
        } finally {
            unregisterReceiver(rx)
        }
    }

    private fun forget() {
        val address = store.address ?: return
        lifecycleScope.launch {
            runCatching { link?.send("unpair") }  // the clock forgets this phone too
            LinkService.stop(this@MainActivity)
            Live.link?.close()
            SyncWorker.cancel(this@MainActivity)
            Presence.stop(this@MainActivity, address)
            store.address = null
            val cdm = getSystemService(CompanionDeviceManager::class.java)
            if (Build.VERSION.SDK_INT >= 33) cdm.myAssociations.filter { it.deviceMacAddress?.toString().equals(address, true) }.forEach { cdm.disassociate(it.id) }
            else @Suppress("DEPRECATION") cdm.disassociate(address)
            runCatching {  // drop the bond as well (hidden API, but the only way short of system settings)
                val dev = getSystemService(BluetoothManager::class.java).adapter.getRemoteDevice(address)
                dev.javaClass.getMethod("removeBond").invoke(dev)
            }
            web.reload()
        }
    }

    /** Asks for notifications (Android 13+), or opens their settings once Android stops asking. */
    private fun allowNotifications() {
        if (Build.VERSION.SDK_INT >= 33 &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) != android.content.pm.PackageManager.PERMISSION_GRANTED
        ) notifPermission.launch(Manifest.permission.POST_NOTIFICATIONS)
        else openNotificationSettings()
    }

    private fun openNotificationSettings() {
        runCatching { startActivity(Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(Settings.EXTRA_APP_PACKAGE, packageName)) }
            .onFailure { startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:$packageName"))) }
    }

    /** Opens the system screen that lets the app run in the background (HyperOS and others are strict). */
    private fun allowBackground() {
        val pm = getSystemService(PowerManager::class.java)
        val i = if (pm.isIgnoringBatteryOptimizations(packageName)) {
            Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:$packageName"))
        } else {
            @SuppressLint("BatteryLife")
            Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, Uri.parse("package:$packageName"))
        }
        startActivity(i)
    }

    // ---- the app's own updates (AppUpdate); the page shows them in its "Actualizaciones" card ----
    private var appOffer: JSONObject? = null
    private var installing = false

    private fun checkApp() {
        lifecycleScope.launch {
            appOffer = AppUpdate.check(this@MainActivity)
            js("appOffer", appOffer?.let { JSONObject.quote(it.toString()) } ?: "null")
        }
    }

    private fun installApp() {
        val app = appOffer ?: return
        if (!AppUpdate.mayInstall(this)) {
            js("appUpdateState", JSONObject.quote("Activa «Permitir de esta fuente» para Marea, vuelve y pulsa otra vez"))
            startActivity(AppUpdate.allowInstallIntent(this))
            return
        }
        if (installing) return
        installing = true
        lifecycleScope.launch {
            try {
                AppUpdate.install(this@MainActivity, app) { js("appUpdateState", JSONObject.quote(it)) }
                js("appUpdateState", JSONObject.quote("Confirma la instalación en la ventana de Android"))
            } catch (e: Exception) {
                js("appUpdateState", JSONObject.quote("No se pudo actualizar: ${e.message}"))
            } finally {
                installing = false
            }
        }
    }

    // ---- the clock's firmware, through the phone (ClockUpdate): no Wi-Fi needed on the clock ----
    private var updatingClock = false

    private fun updateClock(entry: JSONObject) {
        fun say(t: String) = js("clockUpdateState", JSONObject.quote(t))
        val l = link ?: return say("El reloj no está conectado")
        if (updatingClock) return
        updatingClock = true
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)  // the transfer takes a few minutes
        lifecycleScope.launch {
            var file: java.io.File? = null
            try {
                say("Descargando la ${entry.getString("version")}…")
                file = ClockUpdate.download(this@MainActivity, entry) { say("Descargando… $it %") }
                say("Pasando al reloj…")
                ClockUpdate.send(l, file, entry) { say("Pasando al reloj… $it %") }
                say("Listo: el reloj se reinicia con la ${entry.getString("version")}")
                // The page tells the user it is restarting and reconnecting (not an error), then checks
                // the version it comes back with
                js("clockRebooting", JSONObject.quote(entry.getString("version")))
            } catch (e: Exception) {
                say("No se pudo actualizar: ${e.message}. El reloj sigue con su versión.")
            } finally {
                file?.delete()
                updatingClock = false
                window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
            }
        }
    }

    /** What the page may call. Runs on a WebView thread: work goes to the UI thread / lifecycle scope. */
    inner class Bridge {
        @JavascriptInterface fun ready() = runOnUiThread {
            pageReady = true
            js("clockState", (link?.ready == true).toString())
            connectIfPaired()
        }
        @JavascriptInterface fun paired() = store.address != null
        @JavascriptInterface fun pick() = runOnUiThread { this@MainActivity.pick() }
        @JavascriptInterface fun send(cmd: String): Boolean {
            val l = link?.takeIf { it.ready } ?: return false
            lifecycleScope.launch { runCatching { l.send(cmd) }.onFailure { Log.w(TAG, "send: ${it.message}") } }
            return true
        }
        @JavascriptInterface fun info(): String = JSONObject()
            .put("address", store.address ?: "")
            .put("lastSync", store.lastSyncMs)
            .put("lastResult", store.lastResult)
            .put("every", SyncWorker.PERIOD_MIN)
            .put("permanent", LinkService.running)
            .put("phone", Phone.hasAccess(this@MainActivity))
            .put("phoneOn", Phone.watch != null)  // granted and actually running (Xiaomi's autostart can stop it)
            .put("mic", Voice.allowed(this@MainActivity))
            .put("follow", Place.active(this@MainActivity))
            .put("background", getSystemService(PowerManager::class.java).isIgnoringBatteryOptimizations(packageName))
            .put("notif", androidx.core.app.NotificationManagerCompat.from(this@MainActivity).areNotificationsEnabled())
            .put("maker", Build.MANUFACTURER.lowercase())
            .put("sdk", Build.VERSION.SDK_INT)
            .toString()
        @JavascriptInterface fun syncNow() {
            val l = link ?: return SyncWorker.runNow(this@MainActivity)
            lifecycleScope.launch {  // the open link syncs at once; without it, the worker connects
                runCatching { SyncWorker.record(store, SyncSession(l, Net::weatherCommand, here = Place.here(this@MainActivity)).run()) }
                    .onFailure { store.lastResult = "falló: ${it.message}" }
            }
        }
        @JavascriptInterface fun forget() = runOnUiThread { this@MainActivity.forget() }
        @JavascriptInterface fun allowBackground() = runOnUiThread { this@MainActivity.allowBackground() }
        @JavascriptInterface fun allowPhone() = runOnUiThread { this@MainActivity.allowPhone() }
        @JavascriptInterface fun allowNotifications() = runOnUiThread { this@MainActivity.allowNotifications() }
        /** The app's page in the system settings (Xiaomi keeps autostart and its battery saver there). */
        @JavascriptInterface fun openAppPage() = runOnUiThread {
            startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:$packageName")))
        }
        // Find the watch / the phone (Find.kt)
        @JavascriptInterface fun findWatch(on: Boolean): Boolean {
            if (on) LinkService.start(this@MainActivity)
            return Find.watch(on)
        }
        @JavascriptInterface fun findInfo(): String = JSONObject()
            .put("connected", Live.ready)
            .put("lastSeen", store.lastSeenMs)
            .put("ringing", Find.watchRinging)
            .put("pending", Find.pending)
            .put("phone", Find.phoneRinging)
            .toString()
        @JavascriptInterface fun readSignal() {
            val l = Live.link?.takeIf { it.ready } ?: return js("findSignal", "null")
            lifecycleScope.launch { js("findSignal", (runCatching { l.rssi() }.getOrNull())?.toString() ?: "null") }
        }
        // ---- Mis esferas (CustomFaces): answers come back through window.customReply(json)
        private fun reply(o: JSONObject) = js("customReply", JSONObject.quote(o.toString()))
        @JavascriptInterface fun customLocal(): String = CustomFaces.local(this@MainActivity).toString()
        /** The watch's list: {"t":"cust","sd":..,"sel":..,"list":[...]} or {"t":"cust","err":..}. */
        @JavascriptInterface fun customWatch() {
            val l = Live.link?.takeIf { it.ready } ?: return reply(JSONObject().put("t", "cust").put("err", "sin conexión"))
            lifecycleScope.launch {
                val r = runCatching { l.exchange("cust list", "cust", 8_000) { true } }
                reply(r.getOrNull() ?: JSONObject().put("t", "cust").put("err", r.exceptionOrNull()?.message ?: "error"))
            }
        }
        /** Saves a face on the phone and sends it to the watch; replies {"t":"save","pct":..} and {"t":"save","ok":..}. */
        /**
         * Saves a face (its files: name -> base64) on the phone and sends it to the watch: every picture
         * if [all] (a face the watch does not have), otherwise only the pictures that changed.
         */
        @JavascriptInterface fun customSave(id: Int, json: String, files: String, all: Boolean) {
            val f = runCatching { JSONObject(files) }.getOrElse { JSONObject() }
            val d = runCatching { CustomFaces.store(this@MainActivity, id, json, f) }
                .getOrElse { return reply(JSONObject().put("t", "save").put("ok", false).put("msg", it.message)) }
            val l = Live.link?.takeIf { it.ready }
                ?: return reply(JSONObject().put("t", "save").put("ok", false).put("msg", "guardada en el móvil; el reloj no está conectado"))
            lifecycleScope.launch {
                window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                val only = if (all) null else f.keys().asSequence().toSet()
                val r = runCatching { CustomFaces.send(l, d, only) { reply(JSONObject().put("t", "save").put("pct", it)) } }
                window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                val e = r.exceptionOrNull()
                // it is on the phone either way: say so when the watch had no room for it
                val msg = if (e is CustomFaces.NoRoom) "guardada en el móvil; ${e.message}" else e?.message ?: ""
                reply(JSONObject().put("t", "save").put("ok", r.isSuccess).put("msg", msg))
            }
        }
        /**
         * A trial before saving: the face's files go to the watch's /esferas/999 (never listed there) and
         * it shows it for a while; nothing is kept on the phone. Replies {"t":"try","pct"|"ok",..}.
         */
        @JavascriptInterface fun customTry(json: String, files: String) {
            val l = Live.link?.takeIf { it.ready } ?: return reply(JSONObject().put("t", "try").put("ok", false).put("msg", "el reloj no está conectado"))
            lifecycleScope.launch {
                window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                val r = runCatching {
                    val d = File(cacheDir, "prueba").apply { deleteRecursively() }
                    CustomFaces.storeIn(d, json, JSONObject(files))
                    CustomFaces.send(l, d, null, "999") { reply(JSONObject().put("t", "try").put("pct", it)) }
                    l.send("cust try 999")
                }
                window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                reply(JSONObject().put("t", "try").put("ok", r.isSuccess).put("msg", r.exceptionOrNull()?.message ?: ""))
            }
        }
        /** Every face kept on the phone, to the watch again (a new card); replies {"t":"restore",..}. */
        /** The faces kept on the phone to the watch again: ids "3,5" (only those) or "" (all). */
        @JavascriptInterface fun customRestore(ids: String) {
            val l = Live.link?.takeIf { it.ready } ?: return reply(JSONObject().put("t", "restore").put("ok", false).put("msg", "sin conexión"))
            lifecycleScope.launch {
                val only = ids.split(',').mapNotNull { it.trim().toIntOrNull() }.toSet()
                val dirs = CustomFaces.dir(this@MainActivity).listFiles()?.filter {
                    val id = it.name.toIntOrNull()
                    id != null && (only.isEmpty() || id in only) && File(it, "face.json").exists()
                }.orEmpty()
                var fail: String? = null
                for ((i, d) in dirs.withIndex()) {
                    val r = runCatching { CustomFaces.send(l, d) { reply(JSONObject().put("t", "restore").put("pct", (i * 100 + it) / dirs.size)) } }
                    if (r.isFailure) { fail = r.exceptionOrNull()?.message; break }
                }
                reply(JSONObject().put("t", "restore").put("ok", fail == null).put("msg", fail ?: "").put("n", dirs.size))
            }
        }
        @JavascriptInterface fun customDelete(id: Int, onWatch: Boolean) {
            CustomFaces.delete(this@MainActivity, id)
            if (onWatch) Live.link?.takeIf { it.ready }?.let { l -> lifecycleScope.launch { runCatching { l.send("cust del $id") } } }
        }
        @JavascriptInterface fun customCmd(cmd: String) {  // "cust sel N" / "cust try N"
            if (!cmd.startsWith("cust ")) return
            Live.link?.takeIf { it.ready }?.let { l -> lifecycleScope.launch { runCatching { l.send(cmd) } } }
        }
        @JavascriptInterface fun reconnect() = LinkService.reconnect(this@MainActivity)
        @JavascriptInterface fun linkInfo(): String = JSONObject()
            .put("phase", Live.phase).put("notFound", Live.notFound).put("lastSeen", store.lastSeenMs)
            .put("bt", Live.bluetoothOn(this@MainActivity)).toString()
        /** Android's dialog that asks to switch Bluetooth on (the user answers it). */
        @JavascriptInterface fun enableBluetooth() = runOnUiThread {
            runCatching { btEnable.launch(Intent(android.bluetooth.BluetoothAdapter.ACTION_REQUEST_ENABLE)) }
                .onFailure { startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS)) }
        }
        @JavascriptInterface fun stopPhone() = Find.stopPhone(this@MainActivity, tellWatch = true)
        /** "Seguir al móvil": asks for the coarse location the first time, then syncs to move the city. */
        @JavascriptInterface fun followPhone(on: Boolean) = runOnUiThread {
            if (on && !Place.allowed(this@MainActivity)) {
                locPermission.launch(android.Manifest.permission.ACCESS_COARSE_LOCATION)
                return@runOnUiThread
            }
            Place.setEnabled(this@MainActivity, on)
            if (on) { LinkService.mic(this@MainActivity); syncNow() }
        }
        @JavascriptInterface fun allowVoice() = runOnUiThread { micPermission.launch(android.Manifest.permission.RECORD_AUDIO) }
        @JavascriptInterface fun appVersion(): String = AppUpdate.installedName(this@MainActivity)
        @JavascriptInterface fun checkApp() = runOnUiThread { this@MainActivity.checkApp() }
        @JavascriptInterface fun installApp() = runOnUiThread { this@MainActivity.installApp() }
        /** The watch's entry of the manifest (boards.<board>) for the page, through clockOffer(). */
        @JavascriptInterface fun checkClock(board: String) {
            lifecycleScope.launch {
                val r = runCatching { withContext(Dispatchers.IO) { Firmware.entry(Net.getJson(Firmware.manifestUrl), board) } }
                js("clockOffer", r.getOrNull()?.let { JSONObject.quote(it.toString()) } ?: if (r.isSuccess) "null" else JSONObject.quote("error"))
            }
        }
        @JavascriptInterface fun canUpdateClock() = Live.link?.takeIf { it.ready }?.canOta == true
        @JavascriptInterface fun updateClock(entry: String) {
            val e = runCatching { JSONObject(entry) }.getOrNull() ?: return
            runOnUiThread { this@MainActivity.updateClock(e) }
        }
    }

    companion object {
        private const val TAG = "C6Clock"
    }
}
