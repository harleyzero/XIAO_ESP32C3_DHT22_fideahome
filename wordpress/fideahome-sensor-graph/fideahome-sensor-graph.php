<?php
/**
 * Plugin Name: Fideahome Sensor Graph
 * Description: Flask APIの温湿度データをChart.jsで表示するショートコード[sensor_graph]を追加します。
 * Version: 1.0.0
 * Author: harleyzero
 * License: GPL-2.0-or-later
 */

if ( ! defined( 'ABSPATH' ) ) {
    exit;
}

/**
 * グラフ描画に必要なCSSとJavaScriptを登録します。
 * Chart.jsはバージョンを固定し、ページごとの差異を防ぎます。
 */
function fideahome_sensor_register_assets() {
    wp_register_script(
        'fideahome-chartjs',
        'https://cdn.jsdelivr.net/npm/chart.js@4.4.7/dist/chart.umd.min.js',
        array(),
        '4.4.7',
        true
    );

    wp_register_style(
        'fideahome-sensor-graph',
        plugins_url( 'sensor-graph.css', __FILE__ ),
        array(),
        '1.0.0'
    );

    wp_register_script(
        'fideahome-sensor-graph',
        plugins_url( 'sensor-graph.js', __FILE__ ),
        array( 'fideahome-chartjs' ),
        '1.0.0',
        true
    );
}
add_action( 'wp_enqueue_scripts', 'fideahome_sensor_register_assets' );

/**
 * [sensor_graph]ショートコードのHTMLを生成します。
 *
 * API URLは同一サイト上の相対URLとしてJavaScriptへ渡します。
 * Nginxが/sensor以下をFlaskへ転送するため、CORSやMixed Contentを避けられます。
 */
function fideahome_sensor_graph_shortcode() {
    wp_enqueue_style( 'fideahome-sensor-graph' );
    wp_enqueue_script( 'fideahome-sensor-graph' );

    wp_localize_script(
        'fideahome-sensor-graph',
        'FideahomeSensorConfig',
        array(
            'devicesUrl' => home_url( '/sensor/devices' ),
            'dataUrl'    => home_url( '/sensor/data' ),
            'defaultDevice' => 'fideahome',
            'defaultPeriod' => '7d',
        )
    );

    ob_start();
    ?>
    <section class="fideahome-sensor" data-sensor-graph>
        <div class="fideahome-sensor__controls">
            <label>
                <span>送信機</span>
                <select data-sensor-device aria-label="表示する送信機">
                    <option value="fideahome">fideahome</option>
                </select>
            </label>

            <div class="fideahome-sensor__periods" aria-label="表示期間">
                <button type="button" data-sensor-period="24h">24時間</button>
                <button type="button" data-sensor-period="7d" aria-pressed="true">1週間</button>
                <button type="button" data-sensor-period="30d">1か月</button>
            </div>
        </div>

        <p class="fideahome-sensor__status" data-sensor-status role="status">
            センサーデータを読み込んでいます...
        </p>

        <div class="fideahome-sensor__chart-wrap">
            <canvas data-sensor-canvas aria-label="温度と湿度の推移グラフ"></canvas>
        </div>
    </section>
    <?php
    return ob_get_clean();
}
add_shortcode( 'sensor_graph', 'fideahome_sensor_graph_shortcode' );
