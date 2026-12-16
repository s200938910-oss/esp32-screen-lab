#pragma once

// ESP32-C3FH4 1.9 英寸触摸一体板，屏幕引脚定义在 platformio.ini。
constexpr int ScreenWidth = 320;
constexpr int ScreenHeight = 170;
constexpr int ScreenRotation = 1;
constexpr int Backlight = 0;
constexpr int TouchSda = 4;
constexpr int TouchScl = 5;
constexpr int TouchReset = 2;
constexpr int TouchIrq = 3;
constexpr int TouchAddress = 0x15;

// 触摸原始 X 对应横屏的短边。实测顶端截在 99，底端截在 1。
// 原始 X 为 81 和 39 的点分别落在显示坐标 y≈66 和 y≈104。
constexpr int TouchRawTop = 99;
constexpr int TouchRawBottom = 1;
constexpr int TouchYIntercept = 146;
constexpr int TouchHeaderY = 19;
