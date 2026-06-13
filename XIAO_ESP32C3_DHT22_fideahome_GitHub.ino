/*
  =============================================================================
  XIAO ESP32C3 + DHT22 温湿度測定・HTTPS送信プログラム
  =============================================================================

  【このプログラムの目的】
  XIAO ESP32C3に接続したDHT22から温度と湿度を測定し、測定値の平均を
  fideafact.ddns.netの受信サーバーへHTTPSで送信します。

  この送信機の識別名（device_id）は「fideahome」です。
  サーバーは、この識別名を使って複数の送信機のデータを区別します。

  【システム構成】

    DHT22温湿度センサー
            |
            | 温度・湿度をデジタル信号で取得
            v
    XIAO ESP32C3（このプログラムを実行）
            |
            | Wi-Fi接続後、JSON形式でHTTPS POST送信
            v
    https://fideafact.ddns.net/sensor
            |
            | device_id、温度、湿度、有効測定数を保存
            v
    WordPressのグラフ表示ページ

  【1回の動作の全体的な流れ】
  1. ディープスリープから起動するとsetup()が最初から実行されます。
  2. Wi-Fiを切った省電力状態でDHT22を起動します。
  3. DHT22の安定を2秒待ちます。
  4. 3秒間隔で合計12回、温度と湿度を測定します。
  5. 正常に読めた値だけを合計し、その平均値を計算します。
  6. 12回中6回以上正常に読めた場合だけ、送信処理へ進みます。
  7. Wi-Fiへ接続し、サーバー名のDNS確認を行います。
  8. 温度・湿度の平均値をJSON形式にしてHTTPSで送信します。
  9. 送信に失敗した場合は最大3回まで再試行します。
 10. 送信終了後にWi-Fiを切り、30分間ディープスリープします。
 11. 30分後に再起動し、上記1から同じ処理を繰り返します。

  【測定失敗時の動作】
  有効な測定が6回未満の場合は、不正確な平均値をサーバーへ送信しません。
  シリアルモニターへ理由を表示して、そのまま30分間休止します。

  【通信失敗時の動作】
  Wi-Fi接続またはHTTPS送信に失敗すると、最大3回まで送信を試します。
  それでも失敗した場合は今回の送信を終了し、30分後に再測定します。

  【サーバーへ送るJSONの例】
  {
    "device_id": "fideahome",
    "temperature": 27.65,
    "humidity": 44.32,
    "sample_count": 12
  }

  【DHT22の配線】
  DHT22 VCC  -> XIAO ESP32C3 3V3
  DHT22 DATA -> XIAO ESP32C3 D2
  DHT22 GND  -> XIAO ESP32C3 GND

  3V3とDATAの間には、4.7kΩから10kΩのプルアップ抵抗を接続します。

  【シリアルモニター設定】
  通信速度: 115200 bps

  【重要】
  Wi-Fiの接続情報は、GitHubへ公開しないsecrets.hから読み込みます。
  secrets.example.hをsecrets.hへ複製し、自分の接続情報を設定してください。
  =============================================================================
*/

// Wi-Fi接続機能を利用するためのESP32標準ライブラリです。
#include <WiFi.h>

// HTTPS（暗号化通信）でサーバーへ接続するためのライブラリです。
#include <WiFiClientSecure.h>

// HTTPのPOST要求を簡単に送信するためのライブラリです。
#include <HTTPClient.h>

// DHT22から温度・湿度を読み取るためのAdafruit DHTライブラリです。
#include <DHT.h>

// Wi-FiのSSIDとパスワードは、Git管理対象外のsecrets.hから読み込みます。
// 初回利用時はsecrets.example.hをsecrets.hへ複製して設定してください。
#include "secrets.h"

// DHT22のDATA端子を接続するXIAO ESP32C3側のピンです。
// XIAO基板上の「D2」と表示された端子を使用します。
#define DHT_PIN D2

// 使用するセンサーの種類をDHT22に指定します。
#define DHT_TYPE DHT22

// DNS確認に使うサーバーのホスト名です。
const char* SERVER_HOST = "fideafact.ddns.net";

// 温湿度データをPOST送信する受信APIのURLです。
const char* SERVER_URL = "https://fideafact.ddns.net/sensor";

// この送信機をサーバー側で識別するための固有名です。
// 2台目以降は、各送信機で重複しない名前に変更します。
const char* DEVICE_ID = "fideahome";

// 1回の起動でDHT22を測定する総回数です。
constexpr int SAMPLE_COUNT = 12;

// 平均値を有効と判断するために必要な、最低の正常測定回数です。
// 12回測定して6回未満しか成功しなければ、今回は送信しません。
constexpr int MIN_VALID_SAMPLES = 6;

// 各測定の間隔です。単位はミリ秒なので、3000ミリ秒は3秒です。
constexpr unsigned long SAMPLE_INTERVAL_MS = 3000;

// Wi-Fi接続を待つ最長時間です。30000ミリ秒は30秒です。
constexpr unsigned long WIFI_TIMEOUT_MS = 30000;

// HTTPS送信に失敗したときの最大試行回数です。
constexpr int SEND_RETRY_COUNT = 3;

// ディープスリープ時間です。
// ESP32のタイマーはマイクロ秒単位なので、30分 x 60秒 x 1,000,000で指定します。
// ULLは大きな整数を64ビット符号なし整数として計算させるための指定です。
constexpr uint64_t SLEEP_US = 30ULL * 60ULL * 1000000ULL;

// 上で指定したピンとセンサー種類を使ってDHT制御オブジェクトを作ります。
DHT dht(DHT_PIN, DHT_TYPE);

/*
  Wi-Fi接続を完全に切り、無線機能を停止します。

  測定中やディープスリープ前に呼び出すことで、消費電力を抑えます。
  WiFi.disconnect(true)のtrueは、現在の接続情報を切断する指定です。
*/
void disconnectWiFi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(100);  // 無線機能が停止するまで短時間待ちます。
}

/*
  Wi-Fiを切断してから、30分間のディープスリープへ移行します。

  ディープスリープ中はCPUとWi-Fiの大部分が停止するため、消費電力を
  大幅に減らせます。30分後のタイマー起動では通常のloop()継続ではなく、
  ESP32が再起動した状態となりsetup()から処理が始まります。
*/
void enterDeepSleep() {
  disconnectWiFi();
  Serial.println("30分間ディープスリープに入ります");

  // 表示待ちの文字が残らないよう、シリアル送信完了を待ちます。
  Serial.flush();

  // SLEEP_USマイクロ秒後にESP32を起こすタイマーを設定します。
  esp_sleep_enable_timer_wakeup(SLEEP_US);

  // ここでディープスリープを開始します。通常、この後の行へは進みません。
  esp_deep_sleep_start();
}

/*
  Wi-Fiへ接続し、サーバー名がDNSでIPアドレスへ変換できるか確認します。

  戻り値:
    true  = Wi-Fi接続とDNS確認の両方に成功
    false = Wi-Fi接続またはDNS確認に失敗
*/
bool connectWiFi() {
  // ESP32を無線LAN子機（Station）として動作させます。
  WiFi.mode(WIFI_STA);

  // 通信中の応答を優先するため、Wi-Fi接続中の省電力機能を停止します。
  WiFi.setSleep(false);

  // 指定したSSIDとパスワードで接続を開始します。
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Wi-Fi接続中");
  unsigned long started = millis();  // 接続開始時点の起動後経過時間です。

  // 接続完了、または30秒の時間切れになるまで0.5秒ごとに確認します。
  while (WiFi.status() != WL_CONNECTED && millis() - started < WIFI_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }

  // 時間内に接続できなかった場合は、Wi-Fiを停止して失敗を返します。
  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("\nWi-Fi接続失敗 status=%d\n", WiFi.status());
    disconnectWiFi();
    return false;
  }

  // 接続成功時のIPアドレスと電波強度を診断情報として表示します。
  Serial.println("\nWi-Fi接続完了");
  Serial.printf("IP: %s\n", WiFi.localIP().toString().c_str());
  Serial.printf("RSSI: %d dBm\n", WiFi.RSSI());

  // DDNSのホスト名を実際のIPアドレスへ変換できるか確認します。
  // ここで失敗する場合は、DNS、ルーター、インターネット接続などを確認します。
  IPAddress serverIp;
  if (!WiFi.hostByName(SERVER_HOST, serverIp)) {
    Serial.println("DNS解決失敗");
    disconnectWiFi();
    return false;
  }

  Serial.printf("DNS: %s -> %s\n", SERVER_HOST, serverIp.toString().c_str());

  // Wi-Fi接続直後の通信を安定させるため、HTTPS開始前に1.5秒待ちます。
  delay(1500);
  return true;
}

/*
  DHT22を12回測定し、正常に読めた測定値だけで平均を計算します。

  引数は参照（&）で受け取っているため、この関数内で計算した値を
  呼び出し元の変数へ直接返せます。

  avgTemp     = 正常な温度測定値の平均を格納
  avgHumidity = 正常な湿度測定値の平均を格納
  validCount  = 正常に測定できた回数を格納

  戻り値:
    true  = 有効測定数が6回以上あり、平均値を使用できる
    false = 有効測定数が6回未満で、送信に使用できない
*/
bool readAverage(float& avgTemp, float& avgHumidity, int& validCount) {
  // 正常な測定値を加算していく変数です。
  float tempTotal = 0.0F;
  float humidityTotal = 0.0F;
  validCount = 0;

  // DHT22は電源投入・初期化直後に値が安定しない場合があるため2秒待ちます。
  delay(2000);

  // SAMPLE_COUNT（12回）に達するまで測定を繰り返します。
  for (int i = 0; i < SAMPLE_COUNT; i++) {
    // DHT22から湿度と温度（摂氏）を読み取ります。
    float humidity = dht.readHumidity();
    float temperature = dht.readTemperature();

    // 次のすべてを満たす値だけを正常な測定値として採用します。
    // 1. NaN（読み取り不能を表す値）ではない
    // 2. 温度がDHT22の想定測定範囲である-40～80°C以内
    // 3. 湿度が0～100%以内
    if (!isnan(temperature) && !isnan(humidity) &&
        temperature >= -40.0F && temperature <= 80.0F &&
        humidity >= 0.0F && humidity <= 100.0F) {
      tempTotal += temperature;
      humidityTotal += humidity;
      validCount++;
      Serial.printf("%d/%d: 温度 %.1f°C 湿度 %.1f%%\n",
                    i + 1, SAMPLE_COUNT, temperature, humidity);
    } else {
      // 異常値は合計にも有効測定数にも含めません。
      Serial.printf("%d/%d: 読み取りエラー\n", i + 1, SAMPLE_COUNT);
    }

    // 最後の測定後には待つ必要がないため、1～11回目の後だけ3秒待ちます。
    if (i < SAMPLE_COUNT - 1) {
      delay(SAMPLE_INTERVAL_MS);
    }
  }

  // 正常に読めた回数が最低条件を満たさない場合、平均を使用しません。
  if (validCount < MIN_VALID_SAMPLES) {
    Serial.printf("有効測定数不足: %d/%d\n", validCount, SAMPLE_COUNT);
    return false;
  }

  // 合計値を正常測定回数で割り、温度と湿度の平均を計算します。
  avgTemp = tempTotal / validCount;
  avgHumidity = humidityTotal / validCount;
  return true;
}

/*
  平均温度・平均湿度・有効測定数をJSON形式にし、HTTPSで送信します。

  temperature = readAverage()で計算した平均温度
  humidity    = readAverage()で計算した平均湿度
  validCount  = 平均計算に使用した正常測定数

  戻り値:
    true  = HTTPステータス200～299を受信し、送信成功
    false = 最大3回試しても送信成功にならなかった
*/
bool sendData(float temperature, float humidity, int validCount) {
  // サーバーへ送るJSON文字列を組み立てます。
  // 温度と湿度は小数点以下2桁に整形します。
  String payload =
    "{\"device_id\":\"" + String(DEVICE_ID) +
    "\",\"temperature\":" + String(temperature, 2) +
    ",\"humidity\":" + String(humidity, 2) +
    ",\"sample_count\":" + String(validCount) + "}";

  Serial.println("送信JSON: " + payload);

  // 1回目から最大3回目まで、成功するか上限に達するまで送信を試します。
  for (int attempt = 1; attempt <= SEND_RETRY_COUNT; attempt++) {
    // Wi-Fiが切れていれば再接続します。接続できなければ次の試行へ進みます。
    if (WiFi.status() != WL_CONNECTED && !connectWiFi()) {
      Serial.printf("送信試行 %d/%d: Wi-Fi接続失敗\n", attempt, SEND_RETRY_COUNT);
      continue;
    }

    // HTTPS暗号化通信に使用するクライアントを作ります。
    WiFiClientSecure client;

    // サーバー証明書を暗号化には使用しますが、証明書の正当性は検証しません。
    // 通信は暗号化されるものの、厳密な安全性が必要ならCA証明書の設定が必要です。
    client.setInsecure();

    // HTTPS通信の読み取り待ち時間を15秒に設定します。
    client.setTimeout(15);

    HTTPClient http;

    // サーバー接続および応答待ちの上限を、それぞれ15秒に設定します。
    http.setConnectTimeout(15000);
    http.setTimeout(15000);

    // 送信後に接続を使い回さず、その都度閉じる設定です。
    http.setReuse(false);

    // HTTPSクライアントと送信先URLをHTTP処理へ登録します。
    if (!http.begin(client, SERVER_URL)) {
      Serial.printf("送信試行 %d/%d: HTTPS初期化失敗\n", attempt, SEND_RETRY_COUNT);
      client.stop();
      continue;
    }

    // 送信本文がJSON形式であることをサーバーへ伝えます。
    http.addHeader("Content-Type", "application/json");

    // 1回の要求が終わったら接続を閉じるようサーバーへ伝えます。
    http.addHeader("Connection", "close");

    // JSONをPOST送信し、HTTPステータスまたは負数の内部エラー番号を受け取ります。
    int statusCode = http.POST(payload);

    if (statusCode > 0) {
      // 正の値ならサーバーからHTTP応答を受け取っています。
      String response = http.getString();
      Serial.printf("送信試行 %d/%d: HTTP %d\n", attempt, SEND_RETRY_COUNT, statusCode);
      Serial.println("応答本文: " + response);

      // HTTPとHTTPSの使用を終了し、通信資源を解放します。
      http.end();
      client.stop();

      // 200～299はHTTPで成功を示す範囲です。
      if (statusCode >= 200 && statusCode < 300) {
        return true;
      }
    } else {
      // 負の値は、接続拒否、時間切れなどESP32内部の通信エラーです。
      // errorToString()を使い、番号だけでなく内容も表示します。
      String errorText = HTTPClient::errorToString(statusCode);
      Serial.printf("送信試行 %d/%d: HTTPエラー %d (%s)\n",
                    attempt, SEND_RETRY_COUNT, statusCode, errorText.c_str());
      http.end();
      client.stop();
    }

    // 次回の試行を新しい接続で行うため、一度Wi-Fiを完全に切ります。
    disconnectWiFi();
    delay(2000);  // 再試行前に2秒待ちます。
  }

  // ここへ到達した場合、すべての送信試行が失敗しています。
  return false;
}

/*
  ESP32の起動時に1回実行されるメイン処理です。

  このプログラムでは、処理の最後に必ずディープスリープへ入ります。
  30分後にタイマーで再起動すると、再びsetup()が先頭から実行されます。
*/
void setup() {
  // シリアルモニターとの通信を115200 bpsで開始します。
  Serial.begin(115200);

  // USBシリアルモニターが準備されるまで1.5秒待ちます。
  delay(1500);

  Serial.println("\nXIAO ESP32C3 DHT22測定開始");

  // 測定中はWi-Fiを使わないため、起動直後に無線機能を停止します。
  disconnectWiFi();

  // DHT22との通信を初期化します。
  dht.begin();

  // 測定結果を受け取る変数を用意します。
  // NANは「まだ有効な数値が入っていない」ことを表します。
  float temperature = NAN;
  float humidity = NAN;
  int validCount = 0;

  // 12回測定し、有効測定数が不足した場合は送信せず休止します。
  if (!readAverage(temperature, humidity, validCount)) {
    Serial.println("測定失敗のため送信しません");
    enterDeepSleep();
  }

  // サーバーへ送信する平均値をシリアルモニターへ表示します。
  Serial.printf("平均値: 温度 %.2f°C 湿度 %.2f%% 有効測定数 %d/%d\n",
                temperature, humidity, validCount, SAMPLE_COUNT);

  // Wi-Fi接続に成功した場合だけHTTPS送信を行います。
  if (connectWiFi()) {
    if (sendData(temperature, humidity, validCount)) {
      Serial.println("送信成功");
    } else {
      Serial.println("全送信試行が失敗しました");
    }
  }

  // 送信の成否にかかわらず、30分間のディープスリープへ入ります。
  enterDeepSleep();
}

/*
  Arduinoではsetup()終了後にloop()が繰り返されますが、このプログラムでは
  setup()の最後でディープスリープへ入るため、通常はloop()を実行しません。

  ディープスリープから復帰したときはloop()へ戻るのではなく、再起動して
  setup()から新しい測定周期を開始します。
*/
void loop() {
  // 意図的に処理を置いていません。
}
