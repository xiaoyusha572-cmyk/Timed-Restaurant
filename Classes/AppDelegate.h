#ifndef  _APP_DELEGATE_H_
#define  _APP_DELEGATE_H_

#include "cocos2d.h"

// 游戏启动和切换前后台时的回调

class  AppDelegate : private cocos2d::Application
{
public:
    AppDelegate();
    virtual ~AppDelegate();

    virtual void initGLContextAttrs();

    // 创建窗口并进入第一个场景
    virtual bool applicationDidFinishLaunching();

    // 切到后台时暂停播放
    virtual void applicationDidEnterBackground();

    // 回到前台时恢复播放
    virtual void applicationWillEnterForeground();
};

#endif

// 模板版权和许可见 licenses/LICENSE_cocos2d-x-template.txt
