# MediQueue — Smart Patient Queue Management System

MediQueue is a local-first hospital queue web application. Its business logic and REST API run in a native **C++17** process using **Crow**. The browser frontend is plain HTML, CSS and JavaScript. SQLite stores records persistently.

> This is a college project / local clinic prototype, not a certified clinical information system. Do not store real patient medical records or deploy it to a public network without a security, privacy, clinical-safety and operational review.

## Technology

- C++17 and Crow HTTP framework
- SQLite with foreign-key enforcement, prepared statements and WAL mode
- OpenSSL PBKDF2-HMAC-SHA256 password hashing and cryptographically random session tokens
- HTML5, CSS3 and vanilla JavaScript
- CMake + vcpkg dependency management

No Node.js backend, Python backend, Emscripten or WebAssembly is used.

## Features

### Administrator
- Sign in to the administrator workspace
- Live overview statistics and doctor-wise queue load
- Search registered patient records by name, patient ID or queue token
- Create, edit, activate and deactivate doctor profiles
- Create a doctor login when adding a clinician
- Monitor department queues and review emergency requests
- View consultation history across doctors

### Doctor
- Doctor-specific sign-in and queue
- Call the next eligible patient
- Complete a consultation and save notes
- Skip and recall patients
- Review a patient's emergency-priority request and approve/remove priority
- View personal consultation history

### Patient
- Register with name, age, phone and doctor selection
- Receive a patient ID and unique doctor-specific daily queue token
- Request emergency review (the request does not grant priority automatically)
- Track waiting position and currently serving token

### Queue policy
- Standard patients are served in FIFO order by their per-doctor registration sequence.
- Emergency priority is a separate, staff-approved tier. Approved emergency entries are selected before standard entries; FIFO remains intact within each tier.
- Only one patient may be in the `serving` state for a doctor at a time.
- Skipped entries can be recalled to the waiting queue.

## Project layout

```text
MediQueue/
├── backend/
│   ├── main.cpp              # Crow routes and local HTTP server
│   ├── database.cpp/.h       # SQLite connection and prepared statement wrapper
│   ├── patient.cpp/.h        # Registration, patient search and token details
│   ├── linked_list.h         # Singly linked list used by patient search results
│   ├── doctor.cpp/.h         # Doctor directory and account creation
│   ├── queue_manager.cpp/.h  # FIFO, priority, consultation and reporting logic
│   └── auth.cpp/.h           # PBKDF2 password hashes and server-side sessions
├── frontend/
│   ├── index.html
│   ├── css/app.css
│   └── js/app.js
├── database/schema.sql
├── scripts/                  # Windows setup, test and run helpers
├── tests/core_tests.cpp
├── CMakeLists.txt
├── CMakePresets.json
├── vcpkg.json
└── README.md
```

## Windows 10/11 setup

### 1. Install the build tools

Install these using their official distribution channels:

1. **Visual Studio 2022** or **Build Tools for Visual Studio 2022**, with the *Desktop development with C++* workload (MSVC, Windows SDK and C++ CMake tools).
2. **CMake 3.21 or later**.
3. **Git for Windows**.

Open **Developer PowerShell for VS 2022** after installation. Verify:

```powershell
cmake --version
cl
 git --version
```

The project does not require Node.js, Python, Emscripten or a browser-side compiler.

### 2. Install vcpkg

If you do not already have vcpkg:

```powershell
cd $env:USERPROFILE
git clone https://github.com/microsoft/vcpkg.git
& "$env:USERPROFILE\vcpkg\bootstrap-vcpkg.bat"
$env:VCPKG_ROOT = "$env:USERPROFILE\vcpkg"
```

If vcpkg is already installed, set `VCPKG_ROOT` to its existing folder instead. The vcpkg manifest in this project installs Crow, SQLite and OpenSSL for the selected Windows triplet. Dependency installation requires an internet connection on the first configure.

### 3. Configure and build

Open PowerShell in the `MediQueue` project root:

```powershell
$env:VCPKG_ROOT = "$env:USERPROFILE\vcpkg"
./scripts/setup-windows.ps1
```

Or run the commands directly:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
```

The preset uses the Visual Studio 2022 x64 generator and the `x64-windows-static` vcpkg triplet. This avoids relying on separate vcpkg DLLs at runtime.

### 4. First launch and credentials

For the first launch, run the helper:

```powershell
./scripts/run-windows.ps1
```

It securely prompts for two initial passwords:

- Admin username: `admin`
- Demo doctor usernames: `ananya`, `vikram`, `meera`

Both passwords must be at least 10 characters. The doctor accounts share the initial demo-doctor password you enter. Choose your own strong values; there are no hardcoded default passwords. Passwords are stored as salted PBKDF2-HMAC-SHA256 hashes, not plaintext.

The initial passwords are needed only when the database is first created. On later launches, run:

```powershell
./scripts/run-windows.ps1
```

Alternatively, start the executable from the project root:

```powershell
./build/Release/mediqueue.exe
```

If starting it manually for the very first time, set these environment variables in that PowerShell process first:

```powershell
$env:MEDIQUEUE_ADMIN_PASSWORD = 'Choose-A-Strong-Admin-Password'
$env:MEDIQUEUE_DEMO_PASSWORD = 'Choose-A-Strong-Doctor-Password'
./build/Release/mediqueue.exe
```

Avoid putting real passwords into shell history. The interactive helper is preferred.

### 5. Open the application

Visit **http://127.0.0.1:18080** in Google Chrome. The server binds to loopback only; it is not exposed to other computers on your network by default. Keep the terminal open while using the application. Press `Ctrl+C` to stop it.

Check the server health endpoint at `http://127.0.0.1:18080/api/health`.

### CMD equivalents

From a Visual Studio Developer Command Prompt, after setting up vcpkg:

```bat
set VCPKG_ROOT=%USERPROFILE%\vcpkg
cmake --preset windows-release
cmake --build --preset windows-release
set MEDIQUEUE_ADMIN_PASSWORD=Choose-A-Strong-Admin-Password
set MEDIQUEUE_DEMO_PASSWORD=Choose-A-Strong-Doctor-Password
build\Release\mediqueue.exe
```

For subsequent launches, once the database exists, the two password variables are not required.

## Tests

Run the included C++ core tests after building:

```powershell
./scripts/test-windows.ps1
```

Or:

```powershell
ctest --preset windows-release
```

On a development machine where Crow is not installed, you can still configure and run only the C++ business-logic tests with the server target disabled:

```bash
cmake -S . -B build-core -DMEDIQUEUE_BUILD_SERVER=OFF -DBUILD_TESTING=ON
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

This core-only mode does **not** build the web server. The Windows application build must use the default `MEDIQUEUE_BUILD_SERVER=ON` and install Crow through vcpkg.

The tests cover password hashing and login checks, registration validation, multi-doctor patient ID uniqueness, emergency priority selection, FIFO within the normal queue, consultation completion, skip/recall, statistics and persistence after closing/reopening SQLite.

### Browser end-to-end smoke test

1. Start the server and open `http://127.0.0.1:18080`.
2. Register a patient from the public registration tab. Record the generated `MQ...` token.
3. Use **Track token** to verify the initial waiting state and position.
4. Sign in as `admin`; confirm that the patient and doctor queue appear in the live dashboard.
5. Sign out, then sign in as the selected doctor (`ananya`, `vikram` or `meera`) using the demo password created at first startup.
6. Call next, verify that the patient becomes `serving`, complete the consultation with a note, and check Consultation History.
7. Register another patient, skip that patient, recall them, and verify the status returns to `waiting`.
8. Register a patient with the emergency-request checkbox. Confirm it appears as **Review requested**, then approve it from the doctor queue. Confirm the emergency tier is called before standard waiting patients while order within each tier remains FIFO.
9. Stop and restart the server; sign in again and confirm patient and consultation records remain in SQLite.

## REST API overview

All routes are served by the C++ Crow process. JSON is used for request and response bodies.

| Method | Endpoint | Access |
|---|---|---|
| GET | `/api/health` | Public |
| POST | `/api/auth/login` | Public; sets HttpOnly session cookie |
| POST | `/api/auth/logout` | Session |
| GET | `/api/auth/me` | Session |
| GET | `/api/doctors` | Public active list; admin sees all |
| POST | `/api/doctors` | Admin |
| PUT | `/api/doctors/{id}` | Admin |
| DELETE | `/api/doctors/{id}` | Admin; soft-deactivates |
| POST | `/api/patients/register` | Public |
| GET | `/api/patients?search=...` | Admin |
| GET | `/api/patients/token/{token}/status` | Public token status |
| GET | `/api/dashboard/stats` | Admin |
| GET | `/api/queues` | Admin |
| GET | `/api/queues/{doctorId}` | Assigned doctor or admin |
| POST | `/api/queues/{doctorId}/call-next` | Assigned doctor or admin |
| POST | `/api/queues/{doctorId}/complete/{entryId}` | Assigned doctor or admin |
| POST | `/api/queues/{doctorId}/skip/{entryId}` | Assigned doctor or admin |
| POST | `/api/queues/{doctorId}/recall/{entryId}` | Assigned doctor or admin |
| POST | `/api/queues/{doctorId}/priority/{entryId}` | Assigned doctor or admin |
| GET | `/api/history` | Authenticated; doctor sees own history |

Authenticated sessions are random, server-side tokens held in memory and transported with an `HttpOnly; SameSite=Strict` cookie. Sessions expire after eight hours and are cleared on server restart. The app is intended for local use; it does not implement production-grade account recovery, audit retention, rate limiting, HTTPS termination or multi-instance session storage.

## Data storage and backup

By default, the database is created at `database/mediqueue.db` relative to the server's current working directory. SQLite WAL mode is enabled. Stop the server before copying the database file for a simple backup. You can override the storage folder with `MEDIQUEUE_DATA_DIR` and the HTTP port with `MEDIQUEUE_PORT`.

## DSA concepts demonstrated

- **Queue / FIFO:** queue sequence numbers and `ORDER BY priority DESC, sequence_no ASC` select the next eligible patient.
- **Hash map:** the in-memory session registry maps random session tokens to authenticated user sessions. Password hashes are not stored in this map.
- **Linked list:** `SinglyLinkedList<Record>` in `backend/linked_list.h` is used by the C++ patient search service to collect and serialize result records in insertion order. SQLite remains the persistent source of truth.
- **Priority queue policy:** emergency approval is a separate priority tier, preserving FIFO ordering within each tier.
- **Searching:** prepared SQL searches by patient name, public ID and queue token; indexed token and patient-name columns support lookup.
- **Sorting:** SQL ordering is used for queue selection and consultation history.

## Troubleshooting

- **Crow package not found:** check `VCPKG_ROOT`, ensure the vcpkg bootstrap completed, then rerun `cmake --preset windows-release` with an internet connection.
- **CMake cannot find MSVC:** use *Developer PowerShell for VS 2022* or *Developer Command Prompt for VS 2022*.
- **Port already in use:** set another port before launch, for example `$env:MEDIQUEUE_PORT='18081'`, then open `http://127.0.0.1:18081`.
- **Forgot a demo password:** there is no plaintext password recovery. For a disposable college demo, stop the server, back up and remove `database/mediqueue.db`, then create a new database and new initial passwords. This deletes the local demo records.
- **Database appears empty:** check the current working directory. The default database folder is relative to the directory from which the executable was started; set `MEDIQUEUE_DATA_DIR` to an absolute folder if you want a fixed location.
