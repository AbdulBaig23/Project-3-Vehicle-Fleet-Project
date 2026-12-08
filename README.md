# Vehicle-Fleet-Project
Vehicle Fleet Project for CS410

## Requirements

- CMake 3.16 or newer
- Ninja
- A C++14-compatible compiler (for example, MinGW-w64/GCC)
- Internet access on the first configure, so CMake can download GoogleTest

## Configure and build (Windows PowerShell)

Open PowerShell in the repository folder and configure a fresh Ninja build
directory:

```powershell
cmake -S . -B build-ninja -G Ninja
```

Build the application:

```powershell
cmake --build build-ninja --target Vehicle_Manager
```

## Run the application

From the repository folder, launch the program:

```powershell
.\build-ninja\Vehicle_Manager.exe
```

The application loads fleet data from `fleet_data.txt` in the current working
directory and saves it after changes and when exiting. If the file does not
exist, the application starts with an empty fleet. Select **8** in the menu to
save and exit.

## Build and run tests

Build the test executable and run the complete suite with CTest:

```powershell
cmake --build build-ninja --target Vehicle_Manager_Test
ctest --test-dir build-ninja --output-on-failure
```

Use the same build directory and generator for subsequent builds. If you have
an older `build` directory configured with a different CMake generator, leave
it in place and continue using `build-ninja`.
