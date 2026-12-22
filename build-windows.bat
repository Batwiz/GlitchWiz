@echo off
setlocal
echo ============================================
echo  GlitchWiz - Windows x64 VST3 Build Script
echo ============================================
echo.

where cmake >nul 2>nul
if errorlevel 1 (
    echo [ERROR] CMake not found. Install CMake from https://cmake.org/download/
    pause
    exit /b 1
)

if not exist "extern\JUCE\CMakeLists.txt" (
    echo [INFO] Cloning JUCE 9.0.7...
    git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE.git extern\JUCE
    if errorlevel 1 (
        echo [ERROR] Failed to clone JUCE. Make sure Git is installed.
        pause
        exit /b 1
    )
)

echo [INFO] Configuring Visual Studio 2022 x64 project...
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 (
    echo [ERROR] CMake configure failed. Ensure Visual Studio 2022 with Desktop C++ workload is installed.
    pause
    exit /b 1
)

echo [INFO] Building GlitchWiz VST3, Standalone EXE, and Tests...
cmake --build build --config Release --target GlitchWiz_VST3 GlitchWiz_Standalone GlitchWizTests --parallel
if errorlevel 1 (
    echo [ERROR] Build failed.
    pause
    exit /b 1
)

echo [INFO] Running tests...
ctest --test-dir build -C Release --output-on-failure

echo.
echo [SUCCESS] Built Windows binaries:
echo   VST3:       build\GlitchWiz_artefacts\Release\VST3\GlitchWiz.vst3
echo   Standalone: build\GlitchWiz_artefacts\Release\Standalone\GlitchWiz.exe
echo.
echo To install the VST3, copy GlitchWiz.vst3 to:
echo   C:\Program Files\Common Files\VST3\
echo.
pause
