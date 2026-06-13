"""XIAO ESP32C3から温湿度を受信し、MariaDBへ保存するFlask API。"""

import os
import re

import mysql.connector
from flask import Flask, jsonify, request


app = Flask(__name__)

# device_idはURLやデータベースで安全に扱える文字だけを許可します。
DEVICE_ID_PATTERN = re.compile(r"^[A-Za-z0-9_-]{1,32}$")

# グラフ画面から指定できる期間を固定し、SQLへ任意文字列が入るのを防ぎます。
PERIOD_INTERVALS = {
    "24h": "1 DAY",
    "7d": "7 DAY",
    "30d": "30 DAY",
}


def get_db():
    """環境変数から接続情報を読み、MariaDB接続を返します。"""
    return mysql.connector.connect(
        host=os.environ.get("SENSOR_DB_HOST", "localhost"),
        port=int(os.environ.get("SENSOR_DB_PORT", "3306")),
        user=os.environ["SENSOR_DB_USER"],
        password=os.environ["SENSOR_DB_PASSWORD"],
        database=os.environ.get("SENSOR_DB_NAME", "sensor_db"),
    )


@app.get("/sensor/health")
def health():
    """Nginx、Flask、MariaDBの疎通確認に使用します。"""
    connection = get_db()
    try:
        cursor = connection.cursor()
        cursor.execute("SELECT 1")
        cursor.fetchone()
    finally:
        connection.close()
    return jsonify(status="ok")


@app.post("/sensor")
def receive():
    """送信機のJSONを検証し、送信機情報と測定値を保存します。"""
    data = request.get_json(silent=True) or {}
    device_id = str(data.get("device_id", "sensor-1")).strip()

    if not DEVICE_ID_PATTERN.fullmatch(device_id):
        return jsonify(error="invalid device_id"), 400

    try:
        temperature = float(data["temperature"])
        humidity = float(data["humidity"])
    except (KeyError, TypeError, ValueError):
        return jsonify(error="temperature and humidity must be numbers"), 400

    # DHT22の仕様範囲外の値は故障値として保存しません。
    if not -40.0 <= temperature <= 80.0:
        return jsonify(error="temperature is outside the accepted range"), 400
    if not 0.0 <= humidity <= 100.0:
        return jsonify(error="humidity is outside the accepted range"), 400

    connection = get_db()
    try:
        cursor = connection.cursor()
        # 新しいdevice_idが届いた場合は、自動的に送信機一覧へ追加します。
        cursor.execute(
            """
            INSERT IGNORE INTO sensor_devices (device_id, display_name)
            VALUES (%s, %s)
            """,
            (device_id, device_id),
        )
        cursor.execute(
            """
            INSERT INTO readings (device_id, temperature, humidity)
            VALUES (%s, %s, %s)
            """,
            (device_id, temperature, humidity),
        )
        connection.commit()
    finally:
        connection.close()

    return jsonify(status="ok"), 200


@app.get("/sensor/devices")
def devices():
    """WordPressの送信機選択欄に表示する一覧を返します。"""
    connection = get_db()
    try:
        cursor = connection.cursor()
        cursor.execute(
            """
            SELECT d.device_id, d.display_name, COUNT(r.id), MAX(r.created_at)
            FROM sensor_devices AS d
            LEFT JOIN readings AS r ON r.device_id = d.device_id
            GROUP BY d.device_id, d.display_name
            ORDER BY d.device_id ASC
            """
        )
        rows = cursor.fetchall()
    finally:
        connection.close()

    return jsonify(
        devices=[
            {
                "device_id": row[0],
                "display_name": row[1],
                "reading_count": row[2],
                "last_seen": row[3].isoformat(sep=" ") if row[3] else None,
            }
            for row in rows
        ]
    )


@app.get("/sensor/data")
def sensor_data():
    """指定した送信機と期間の時系列データをグラフ用JSONで返します。"""
    period = request.args.get("period", "7d")
    device_id = request.args.get("device", "sensor-1").strip()

    if period not in PERIOD_INTERVALS:
        return jsonify(error="period must be 24h, 7d, or 30d"), 400
    if not DEVICE_ID_PATTERN.fullmatch(device_id):
        return jsonify(error="invalid device"), 400

    # intervalは利用者入力ではなく、固定辞書から選んだ値だけをSQLへ入れます。
    interval = PERIOD_INTERVALS[period]
    connection = get_db()
    try:
        cursor = connection.cursor()
        cursor.execute(
            f"""
            SELECT temperature, humidity, created_at
            FROM readings
            WHERE device_id = %s
              AND created_at > NOW() - INTERVAL {interval}
            ORDER BY created_at ASC
            """,
            (device_id,),
        )
        rows = cursor.fetchall()
    finally:
        connection.close()

    return jsonify(
        device_id=device_id,
        period=period,
        data=[
            {
                "temperature": float(row[0]),
                "humidity": float(row[1]),
                "time": row[2].isoformat(sep=" "),
            }
            for row in rows
        ],
    )


if __name__ == "__main__":
    # 開発確認用です。本番環境ではsystemdからGunicornを起動します。
    app.run(host="127.0.0.1", port=5000)
