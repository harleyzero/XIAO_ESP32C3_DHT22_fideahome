/* global Chart, FideahomeSensorConfig */
(function () {
    'use strict';

    /** APIからJSONを取得し、HTTPエラーも例外として扱います。 */
    async function fetchJson(url) {
        const response = await fetch(url, { cache: 'no-store' });
        if (!response.ok) {
            throw new Error(`HTTP ${response.status}`);
        }
        return response.json();
    }

    /** MariaDBの日時文字列を「年月日 時:分」の表示へ変換します。 */
    function formatLabel(value) {
        const [date, time = ''] = String(value).split(' ');
        return `${date.replaceAll('-', '/')} ${time.substring(0, 5)}`;
    }

    /** ページ上にある1個のグラフ領域を初期化します。 */
    async function initializeGraph(root) {
        const select = root.querySelector('[data-sensor-device]');
        const status = root.querySelector('[data-sensor-status]');
        const canvas = root.querySelector('[data-sensor-canvas]');
        const periodButtons = Array.from(root.querySelectorAll('[data-sensor-period]'));
        let chart = null;
        let currentPeriod = FideahomeSensorConfig.defaultPeriod || '7d';

        function setPeriodButtons(period) {
            periodButtons.forEach((button) => {
                const selected = button.dataset.sensorPeriod === period;
                button.setAttribute('aria-pressed', selected ? 'true' : 'false');
                button.disabled = selected;
            });
        }

        async function draw(period, deviceId) {
            currentPeriod = period;
            setPeriodButtons(period);
            status.textContent = 'センサーデータを読み込んでいます...';

            const query = new URLSearchParams({ period, device: deviceId });
            const json = await fetchJson(`${FideahomeSensorConfig.dataUrl}?${query}`);
            const rows = Array.isArray(json.data) ? json.data : [];
            const data = rows
                .map((row) => ({
                    time: String(row.time || ''),
                    temperature: Number(row.temperature),
                    humidity: Number(row.humidity),
                }))
                .filter((row) =>
                    row.time && Number.isFinite(row.temperature) && Number.isFinite(row.humidity)
                );

            if (!data.length) {
                throw new Error('表示できるセンサーデータがありません');
            }

            // 同じcanvasへ再描画する前に古いChartを破棄し、二重描画エラーを防ぎます。
            if (chart) {
                chart.destroy();
            }
            const existingChart = Chart.getChart(canvas);
            if (existingChart) {
                existingChart.destroy();
            }

            chart = new Chart(canvas, {
                type: 'line',
                data: {
                    labels: data.map((row) => formatLabel(row.time)),
                    datasets: [
                        {
                            label: '温度 (°C)',
                            data: data.map((row) => row.temperature),
                            borderColor: '#dc2626',
                            borderWidth: 2,
                            pointRadius: 0,
                            tension: 0.1,
                            spanGaps: true,
                            yAxisID: 'temperature',
                        },
                        {
                            label: '湿度 (%)',
                            data: data.map((row) => row.humidity),
                            borderColor: '#2563eb',
                            borderWidth: 2,
                            pointRadius: 0,
                            tension: 0.1,
                            spanGaps: true,
                            yAxisID: 'humidity',
                        },
                    ],
                },
                options: {
                    responsive: true,
                    maintainAspectRatio: false,
                    animation: false,
                    interaction: { mode: 'index', intersect: false },
                    scales: {
                        x: {
                            ticks: { autoSkip: true, maxTicksLimit: 10, maxRotation: 45 },
                        },
                        temperature: {
                            type: 'linear',
                            position: 'left',
                            title: { display: true, text: '温度 (°C)' },
                        },
                        humidity: {
                            type: 'linear',
                            position: 'right',
                            title: { display: true, text: '湿度 (%)' },
                            grid: { drawOnChartArea: false },
                        },
                    },
                },
            });

            status.textContent = '';
        }

        periodButtons.forEach((button) => {
            button.addEventListener('click', () => {
                draw(button.dataset.sensorPeriod, select.value).catch(showError);
            });
        });

        select.addEventListener('change', () => {
            draw(currentPeriod, select.value).catch(showError);
        });

        function showError(error) {
            console.error('センサーデータ取得エラー:', error);
            status.textContent = `グラフを表示できません: ${error.message}`;
        }

        try {
            const json = await fetchJson(FideahomeSensorConfig.devicesUrl);
            const devices = Array.isArray(json.devices) ? json.devices : [];
            if (devices.length) {
                select.replaceChildren(...devices.map((device) => {
                    const option = document.createElement('option');
                    option.value = device.device_id;
                    option.textContent = device.display_name || device.device_id;
                    return option;
                }));
            }

            const preferred = FideahomeSensorConfig.defaultDevice;
            if (Array.from(select.options).some((option) => option.value === preferred)) {
                select.value = preferred;
            }
            await draw(currentPeriod, select.value);
        } catch (error) {
            showError(error);
        }
    }

    document.addEventListener('DOMContentLoaded', () => {
        document.querySelectorAll('[data-sensor-graph]').forEach(initializeGraph);
    });
}());
