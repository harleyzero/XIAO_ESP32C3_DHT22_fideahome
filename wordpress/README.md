# WordPress設定

このフォルダの`fideahome-sensor-graph`は、温湿度グラフを表示するWordPressプラグインです。

テーマの`functions.php`へ直接コードを追加すると、テーマ更新で消えたり、PHP構文エラーでサイト全体へ影響したりする可能性があります。そのため、公開版では独立したプラグインにしています。

## 1. プラグインを配置する

`fideahome-sensor-graph`フォルダをWordPressサーバーの次の場所へコピーします。

```text
/var/www/html/wp-content/plugins/fideahome-sensor-graph/
```

WordPressの設置場所が異なる場合は、実際の`wp-content/plugins`以下へ置いてください。

## 2. プラグインを有効化する

WordPress管理画面で次を開きます。

```text
プラグイン > インストール済みプラグイン
```

`Fideahome Sensor Graph`の「有効化」を押します。

WP-CLIが利用できる場合:

```bash
wp plugin activate fideahome-sensor-graph
```

## 3. 固定ページへショートコードを配置する

グラフを表示する固定ページの本文には次の1行だけを置きます。

```text
[sensor_graph]
```

ブロックエディターでは「ショートコード」ブロックを使用します。ページ本文へ`<script>`や長いJavaScriptを直接貼る必要はありません。

## 4. API URLについて

プラグインはWordPressと同じドメインの次のURLへアクセスします。

```text
/sensor/devices
/sensor/data?period=7d&device=fideahome
```

WordPressがHTTPSならAPIも同じHTTPSになるため、ブラウザのMixed Content制限を避けられます。Nginx側で`/sensor`をFlaskへ転送しておく必要があります。

## 5. 表示機能

- 送信機一覧をAPIから自動取得
- 24時間、1週間、1か月の切り替え
- 温度と湿度を左右別の目盛りで表示
- 年月日と時刻を横軸へ表示
- 再描画前に古いChartを破棄し、`Canvas is already in use`を防止
- API失敗時にページ上とブラウザコンソールへエラーを表示

## 6. よくある問題

### グラフを表示できません: HTTP 404

Nginxの`/sensor/`設定がないか、Flaskサービスが停止しています。

```bash
sudo systemctl status flask-sensor.service
curl https://example.com/sensor/health
```

### Failed to fetch

URL、DNS、HTTPS証明書、Nginxのリバースプロキシを確認します。ブラウザの開発者ツールのNetworkタブで、実際に要求したURLを確認してください。

### Canvas is already in use

同じページで旧`functions.php`版と新プラグイン版が同時に動いている可能性があります。旧ショートコード定義を削除し、このプラグインだけを有効にします。

### Chart is not defined

Chart.jsのCDNが遮断されています。`fideahome-sensor-graph.php`のChart.js URLへブラウザから接続できるか確認してください。外部CDNを使わない場合はChart.jsをプラグイン内へ保存し、登録URLをローカルファイルへ変更します。

## 既存functions.php版から移行する場合

1. 現在の`functions.php`をバックアップします。
2. `sensor_graph_shortcode()`と`add_shortcode('sensor_graph', ...)`の旧コードを削除します。
3. このプラグインを有効化します。
4. 固定ページ本文を`[sensor_graph]`だけにします。
5. WordPressキャッシュとブラウザキャッシュを消去します。
