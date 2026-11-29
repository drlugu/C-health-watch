@echo off
REM 在 PC 上离线跑计步算法（不需要板子）
REM 用法：双击本文件，或在本目录执行 run_host_test.bat
set GCC=gcc
where gcc >nul 2>&1 || set GCC=D:\tools\w64devkit\w64devkit\bin\gcc.exe
%GCC% -O2 -o basic.exe host_basic.c step_counter.c -lm
%GCC% -O2 -o stress.exe host_stress.c step_counter.c -lm
echo === 基础测试 ===
basic.exe
echo.
echo === 压力测试 ===
stress.exe
echo.
pause