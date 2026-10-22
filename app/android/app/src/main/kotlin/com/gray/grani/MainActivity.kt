package com.gray.grani

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel

class MainActivity : FlutterActivity() {
    // 車子熱點沒有網際網路，Android 會把連線改走行動數據而連不到 ESP32；
    // 把整個 APP 的網路綁在 Wi-Fi 上（對應 lib/services/wifi_binding.dart）
    private var wifiCallback: ConnectivityManager.NetworkCallback? = null

    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        MethodChannel(flutterEngine.dartExecutor.binaryMessenger, "grani/network")
            .setMethodCallHandler { call, result ->
                if (call.method == "bindToWifi") {
                    bindToWifi()
                    result.success(null)
                } else {
                    result.notImplemented()
                }
            }
    }

    private fun bindToWifi() {
        if (wifiCallback != null) return
        val manager = getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
        val request = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .build()
        val callback = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                manager.bindProcessToNetwork(network)
            }

            override fun onLost(network: Network) {
                manager.bindProcessToNetwork(null)
            }
        }
        manager.requestNetwork(request, callback)
        wifiCallback = callback
    }

    override fun onDestroy() {
        wifiCallback?.let {
            val manager = getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
            manager.unregisterNetworkCallback(it)
            manager.bindProcessToNetwork(null)
        }
        wifiCallback = null
        super.onDestroy()
    }
}
