@echo off
cd /d "%~dp0"
chcp 65001 > nul

echo ======================================
echo  极致体积优化编译系统 v6.0 (完美图标版)
echo ======================================

set "W64DEVKIT=.."
set "PATH=%W64DEVKIT%\bin;%PATH%"

taskkill /f /im app.exe >nul 2>nul
del app.exe >nul 2>nul

if not exist "app.ico" (
    echo [错误] 找不到 app.ico 图标文件
    pause
    exit /b
)

echo [1/3] 正在构建精简资源
echo 101 ICON "app.ico" > temp_res.rc
echo 1 24 "app.manifest" >> temp_res.rc
windres temp_res.rc -o temp_res.o

echo [2/3] 正在执行极致体积编译
gcc main.c temp_res.o -o app.exe -mwindows -lws2_32 -Os -s -ffunction-sections -fdata-sections -Wl,--gc-sections

echo [3/3] 正在清理临时文件
del temp_res.rc >nul 2>nul
del temp_res.o >nul 2>nul

echo ------------------------------------
echo  编译流程结束！
echo ------------------------------------

pause