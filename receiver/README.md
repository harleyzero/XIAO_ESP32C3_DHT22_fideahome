# 受信サーバー設定

このフォルダには、ESP32から送信されたJSONを受信し、MariaDBへ保存してWordPressへ返すための公開用サンプルがあります。

## 通信経路

```text
ESP32 --HTTPS--> Nginx --HTTP/localhost--> Gunicorn + Flask --> MariaDB
WordPressブラウザ --HTTPS--> Nginx --HTTP/localhost--> Flask --> MariaDB
```

Flaskの5000番ポートはインターネットへ直接公開せず、`127.0.0.1`だけで待ち受けます。外部通信はNginxのHTTPSを通します。

## 1. MariaDBを準備する

```bash
sudo mariadb < schema.sql
```

実行前に`schema.sql`内の`CHANGE_THIS_PASSWORD`を強いパスワードへ変更してください。同じ値を後述の`.env`にも設定します。

既存の`readings`テーブルへ`device_id`を追加する場合は、事前にバックアップを取得してから構造を確認してください。新規構築なら付属の`schema.sql`をそのまま利用できます。

## 2. Flask環境を作る

```bash
sudo mkdir -p /home/zero/scripts/sensor-api
sudo cp server.py requirements.txt /home/zero/scripts/sensor-api/
sudo chown -R zero:www-data /home/zero/scripts/sensor-api

cd /home/zero/scripts/sensor-api
python3 -m venv venv
./venv/bin/pip install -r requirements.txt
cp .env.example .env
chmod 600 .env
```

`.env`にMariaDBの実際のパスワードを設定します。このファイルはGitHubへ登録しません。

## 3. systemdへ登録する

`flask-sensor.service`のユーザー名とパスが実環境に合っていることを確認します。

```bash
sudo cp flask-sensor.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now flask-sensor.service
sudo systemctl status flask-sensor.service
```

ログは次のコマンドで確認します。

```bash
sudo journalctl -u flask-sensor.service -f
```

## 4. Nginxへリバースプロキシを追加する

`nginx-sensor.conf`の内容を、WordPressを公開しているHTTPSの`server`ブロック内へ追加します。

```bash
sudo nginx -t
sudo systemctl reload nginx
```

Apacheを使用している場合も考え方は同じで、`/sensor`を`http://127.0.0.1:5000/sensor`へ転送します。

## 5. APIを確認する

```bash
curl https://example.com/sensor/health
curl https://example.com/sensor/devices
curl 'https://example.com/sensor/data?period=24h&device=fideahome'
```

手動送信テスト:

```bash
curl -X POST https://example.com/sensor \
  -H 'Content-Type: application/json' \
  -d '{"device_id":"fideahome","temperature":23.5,"humidity":62.4}'
```

成功時はHTTP 200と`{"status":"ok"}`が返ります。

## API一覧

| メソッド | URL | 目的 |
|---|---|---|
| POST | `/sensor` | ESP32から温度・湿度を保存 |
| GET | `/sensor/health` | FlaskとMariaDBの動作確認 |
| GET | `/sensor/devices` | 登録済み送信機一覧を取得 |
| GET | `/sensor/data?period=7d&device=fideahome` | グラフ用データを取得 |

`period`には`24h`、`7d`、`30d`を指定できます。
