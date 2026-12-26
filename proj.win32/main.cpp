#include "main.h"
#include "AppDelegate.h"
#include "cocos2d.h"
#include <imm.h>

USING_NS_CC;

// Windows 启动入口
int WINAPI _tWinMain(HINSTANCE hInstance,
                       HINSTANCE hPrevInstance,
                       LPTSTR    lpCmdLine,
                       int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    // 游戏只接收按键，不需要输入文字
    // 只在游戏线程关闭输入法组字，避免中文输入法拦下操作键
    ImmDisableIME(0);

    // 创建应用后把控制权交给引擎
    AppDelegate app;
    return Application::getInstance()->run();
}

// 模板版权和许可见 licenses/LICENSE_cocos2d-x-template.txt
