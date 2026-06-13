# XIAO ESP32C3 DHT22 温湿度記録システム

Seeed Studio XIAO ESP32C3とDHT22による測定、HTTPS受信、MariaDB保存、WordPressグラフ表示までをまとめたシステムです。

## システム全体図

```text
DHT22
  |
  | 12回測定して平均値を作成
  v
XIAO ESP32C3
  |
  | Wi-Fi / HTTPS POST / JSON
  v
Nginx（HTTPS公開・リバースプロキシ）
  |
  | localhost:5000
  v
Gunicorn + Flask API
  |
  +----> MariaDBへ保存
  |
  +----> WordPressブラウザへJSONを返す
                   |
                   v
             Chart.jsグラフ
```

1回の測定と送信が終わると、ESP32は30分間ディープスリープします。30分後に再起動し、同じ処理を繰り返します。

## リポジトリ構成

| 場所 | 内容 |
|---|---|
| `XIAO_ESP32C3_DHT22_fideahome_GitHub.ino` | ESP32送信側スケッチ |
| `secrets.example.h` | Wi-Fi設定の記入例 |
| `receiver/` | Flask API、MariaDB、systemd、Nginxの設定例 |
| `wordpress/` | WordPressグラフ表示プラグインと導入説明 |

## 導入する順序

1. `receiver/schema.sql`でMariaDBを準備します。
2. `receiver/server.py`をPython仮想環境へ配置します。
3. `receiver/flask-sensor.service`で受信APIを自動起動します。
4. `receiver/nginx-sensor.conf`をHTTPSサイトへ追加します。
5. curlで`/sensor/health`と手動POSTを確認します。
6. WordPressへ`wordpress/fideahome-sensor-graph`を導入します。
7. 固定ページへ`[sensor_graph]`を配置します。
8. ESP32へスケッチを書き込み、シリアルモニターでHTTP 200を確認します。

詳しい受信設定は[`receiver/README.md`](receiver/README.md)、WordPress設定は[`wordpress/README.md`](wordpress/README.md)を参照してください。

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

受信側はこのJSONを検証し、`device_id`ごとにMariaDBへ保存します。`sample_count`は送信側の診断情報であり、公開版の受信APIは温度・湿度・送信機IDを保存します。

## 複数の送信機を追加する

2台目以降は、各ESP32スケッチの`DEVICE_ID`だけを重複しない名前へ変更します。

```cpp
const char* DEVICE_ID = "home_garage";
```

受信APIは初めて見た`device_id`を`sensor_devices`へ自動登録します。WordPressの送信機選択欄にも自動的に追加されます。

使用できる文字は英数字、ハイフン、アンダースコアで、最大32文字です。

## 正常動作の確認

ESP32のシリアルモニターには、概ね次の順で表示されます。

```text
12回の温湿度測定
平均値
Wi-Fi接続完了
DNS解決結果
送信JSON
HTTP 200
30分間ディープスリープ
```

サーバー側では次を確認します。

```bash
sudo systemctl status flask-sensor.service
sudo journalctl -u flask-sensor.service -f
curl https://example.com/sensor/health
curl https://example.com/sensor/devices
```

## シリアルモニター

通信速度は`115200 baud`です。正常に保存された場合、サーバーの実装に応じて`HTTP 200`などの成功ステータスが表示されます。

## セキュリティ上の注意

現在のスケッチは`client.setInsecure()`を使用するため、HTTPS通信は暗号化されますが、接続先証明書の正当性を検証しません。厳密な認証が必要な用途では、CA証明書を設定してください。

また、次の情報はGitHubへ登録しないでください。

- Wi-FiのSSIDとパスワードを記載した`secrets.h`
- MariaDBパスワードを記載した`receiver/.env`
- TLS秘密鍵、Google API認証ファイル、WordPress管理者情報

このリポジトリの`.gitignore`は`secrets.h`と`receiver/.env`を除外しますが、コミット前に`git diff --cached`でも確認してください。
