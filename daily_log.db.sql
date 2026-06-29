CREATE TABLE IF NOT EXISTS daily_log (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    timestamp TEXT NOT NULL,
    user_id INTEGER NOT NULL,
    device_type TEXT NOT NULL,
    device_serial INTEGER NOT NULL,     -- ISO8601 «YYYY-MM-DD HH:MM:SS»
    avg_dose_rate REAL,                 -- средняя мощность дозы, мкЗв/ч
    max_dose_rate REAL,                 -- максимальная мощность дозы
    dose_maed_acc REAL,                 -- накопленная доза МАЭД (абсолют)
    dose_gamma_acc REAL,                -- накопленная гамма-детектора
    dose_neutron_acc REAL,              -- накопленная нейтронного детектора
    thresholds TEXT                     -- JSON-массив превышений порогов:
                                        -- [{"time":"12:05","type":"gamma","value":1.2}, …]
);
