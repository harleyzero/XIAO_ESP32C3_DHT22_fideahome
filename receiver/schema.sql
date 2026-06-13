-- 温湿度データ専用データベースを作成します。
CREATE DATABASE IF NOT EXISTS sensor_db
  CHARACTER SET utf8mb4
  COLLATE utf8mb4_unicode_ci;

USE sensor_db;

-- 送信機の識別名と画面上の表示名を管理します。
CREATE TABLE IF NOT EXISTS sensor_devices (
    device_id VARCHAR(32) NOT NULL,
    display_name VARCHAR(100) NOT NULL,
    created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (device_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 各送信機から受信した温度・湿度を時系列で保存します。
CREATE TABLE IF NOT EXISTS readings (
    id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    device_id VARCHAR(32) NOT NULL,
    temperature DECIMAL(5,2) NOT NULL,
    humidity DECIMAL(5,2) NOT NULL,
    created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    INDEX idx_readings_device_time (device_id, created_at),
    CONSTRAINT fk_readings_device
      FOREIGN KEY (device_id) REFERENCES sensor_devices(device_id)
      ON UPDATE CASCADE ON DELETE RESTRICT
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- 最初の送信機を登録します。既に存在する場合は何もしません。
INSERT IGNORE INTO sensor_devices (device_id, display_name)
VALUES ('fideahome', 'fideahome');

-- 実運用ではCHANGE_THIS_PASSWORDを十分に長いパスワードへ変更してください。
CREATE USER IF NOT EXISTS 'sensoruser'@'localhost'
  IDENTIFIED BY 'CHANGE_THIS_PASSWORD';
GRANT SELECT, INSERT, UPDATE ON sensor_db.* TO 'sensoruser'@'localhost';
FLUSH PRIVILEGES;
