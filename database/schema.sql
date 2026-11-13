PRAGMA foreign_keys = ON;
CREATE TABLE IF NOT EXISTS Users (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  username TEXT NOT NULL UNIQUE,
  password_hash TEXT NOT NULL,
  role TEXT NOT NULL CHECK(role IN ('admin','doctor')),
  doctor_id INTEGER UNIQUE,
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY(doctor_id) REFERENCES Doctors(id) ON DELETE SET NULL
);
CREATE TABLE IF NOT EXISTS Doctors (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  name TEXT NOT NULL,
  department TEXT NOT NULL,
  specialization TEXT NOT NULL DEFAULT '',
  room TEXT NOT NULL DEFAULT '',
  phone TEXT NOT NULL DEFAULT '',
  active INTEGER NOT NULL DEFAULT 1 CHECK(active IN (0,1)),
  created_at TEXT NOT NULL DEFAULT (datetime('now'))
);
CREATE TABLE IF NOT EXISTS Patients (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  public_id TEXT NOT NULL UNIQUE,
  name TEXT NOT NULL,
  age INTEGER NOT NULL CHECK(age BETWEEN 1 AND 120),
  phone TEXT NOT NULL,
  created_at TEXT NOT NULL DEFAULT (datetime('now'))
);
CREATE TABLE IF NOT EXISTS Appointments (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  patient_id INTEGER NOT NULL,
  doctor_id INTEGER NOT NULL,
  department TEXT NOT NULL,
  appointment_date TEXT NOT NULL DEFAULT (date('now')),
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY(patient_id) REFERENCES Patients(id) ON DELETE RESTRICT,
  FOREIGN KEY(doctor_id) REFERENCES Doctors(id) ON DELETE RESTRICT
);
CREATE TABLE IF NOT EXISTS QueueEntries (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  appointment_id INTEGER NOT NULL UNIQUE,
  doctor_id INTEGER NOT NULL,
  token TEXT NOT NULL UNIQUE,
  sequence_no INTEGER NOT NULL,
  status TEXT NOT NULL DEFAULT 'waiting' CHECK(status IN ('waiting','serving','completed','skipped')),
  priority INTEGER NOT NULL DEFAULT 0 CHECK(priority IN (0,1)),
  emergency_requested INTEGER NOT NULL DEFAULT 0 CHECK(emergency_requested IN (0,1)),
  called_at TEXT,
  completed_at TEXT,
  created_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY(appointment_id) REFERENCES Appointments(id) ON DELETE RESTRICT,
  FOREIGN KEY(doctor_id) REFERENCES Doctors(id) ON DELETE RESTRICT
);
CREATE INDEX IF NOT EXISTS idx_queue_doctor_status_sequence ON QueueEntries(doctor_id,status,priority DESC,sequence_no ASC);
CREATE INDEX IF NOT EXISTS idx_queue_token ON QueueEntries(token);
CREATE INDEX IF NOT EXISTS idx_patients_name ON Patients(name COLLATE NOCASE);
CREATE TABLE IF NOT EXISTS Consultations (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  queue_entry_id INTEGER NOT NULL UNIQUE,
  doctor_id INTEGER NOT NULL,
  patient_id INTEGER NOT NULL,
  notes TEXT NOT NULL DEFAULT '',
  outcome TEXT NOT NULL DEFAULT 'completed',
  started_at TEXT,
  ended_at TEXT NOT NULL DEFAULT (datetime('now')),
  FOREIGN KEY(queue_entry_id) REFERENCES QueueEntries(id) ON DELETE RESTRICT,
  FOREIGN KEY(doctor_id) REFERENCES Doctors(id) ON DELETE RESTRICT,
  FOREIGN KEY(patient_id) REFERENCES Patients(id) ON DELETE RESTRICT
);
