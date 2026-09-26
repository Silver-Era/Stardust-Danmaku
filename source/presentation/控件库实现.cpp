/*
控件库实现
raygui 的唯一实现单元

设计要点：
<1>raygui 是单头文件库，全部函数实现由 RAYGUI_IMPLEMENTATION 宏一次性展开；
   该宏只能在整个工程的一个编译单元内定义，否则出现重复定义链接错误，
   故本文件是全工程唯一包含 RAYGUI_IMPLEMENTATION 的地方，且不含任何业务代码
<2>其余需要使用控件的编译单元只写 #include "raygui.h"（不带该宏），
   得到函数声明后直接调用即可
<3>raygui 内部以 GetMousePosition() 取鼠标屏幕坐标，没有鼠标偏移钩子，
   故控件必须绘制在屏幕像素空间，不能套入 view::ui_camera()（否则点击错位）
*/

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"