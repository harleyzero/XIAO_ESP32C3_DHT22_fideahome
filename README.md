# XIAO ESP32C3 DHT22 温湿度送信機

Seeed Studio XIAO ESP32C3とDHT22を使用し、温度・湿度の平均値をHTTPSでサーバーへ送信するArduinoスケッチです。

## 主な動作

1. Wi-Fiを停止した状態でDHT22を12回測定します。
2. 正常に取得できた値の平均温度・平均湿度を計算します。
3. Wi-Fiへ接続し、JSON形式でHTTPS POST送信します。
4. 送信後は30分間ディープスリープします。
5. 30分後に再起動し、同じ処理を繰り返します。

有効な測定が6回未満の場合は送信しません。通信に失敗した場合は最大3回まで再試行します。

## 配線

| DHT22 | XIAO ESP32C3 |
|---|---|
| VCC | 3V3 |
| DATA | D2 |
| GND | GND |

3V3とDATAの間に4.7kΩから10kΩのプルアップ抵抗を接続してください。

## 必要な環境

- Arduino IDE 2.x
- `esp32 by Espressif Systems` 3.3.10
- ボード: `XIAO_ESP32C3`
- DHT sensor library by Adafruit 1.4.7
- Adafruit Unified Sensor 1.1.15

## Wi-Fi設定

`secrets.example.h`を同じフォルダ内で`secrets.h`という名前に複製し、自分のWi-Fi情報を設定します。

```cpp
const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
```

`secrets.h`は`.gitignore`で除外されるため、Wi-FiパスワードはGitHubへ送信されません。

## サーバー設定

スケッチ内の次の値を、使用する受信サーバーに合わせて変更してください。

```cpp
const char* SERVER_HOST = "fideafact.ddns.net";
const char* SERVER_URL = "https://fideafact.ddns.net/sensor";
const char* DEVICE_ID = "fideahome";
```

送信されるJSONの例です。

```json
{
  "device_id": "fideahome",
  "temperature": 27.65,
  "humidity": 44.32,
  "sample_count": 12
}
```

## シリアルモニター

通信速度は`115200 baud`です。正常に保存された場合、サーバーの実装に応じて`HTTP 200`などの成功ステータスが表示されます。

## セキュリティ上の注意

現在のスケッチは`client.setInsecure()`を使用するため、HTTPS通信は暗号化されますが、接続先証明書の正当性を検証しません。厳密な認証が必要な用途では、CA証明書を設定してください。
