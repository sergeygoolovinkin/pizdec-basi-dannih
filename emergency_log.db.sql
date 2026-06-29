CREATE TABLE IF NOT EXISTS emergency_log (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    timestamp TEXT NOT NULL,
    user_id INTEGER NOT NULL,
    device_type TEXT NOT NULL,
    device_serial INTEGER NOT NULL,
    avg_dose_rate REAL,
    max_dose_rate REAL,
    dose_maed_acc REAL,
    dose_gamma_acc REAL,
    dose_neutron_acc REAL,
    period_mode TEXT NOT NULL,          -- "1min", "30min", "1hour"
    thresholds TEXT
);
