/****************************************************************************
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 
 http://www.cocos2d-x.org
 
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 
 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.
 
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 ****************************************************************************/

#include "AppDelegate.h"
#include "background_music.h"
#include "HelloWorldScene.h"
#include "Player/InputProbe.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
#include "Player/mac_game_keys.h"
#endif
#include "OrderFlow/level_scenes.h"
#include <algorithm>
#include <cstdlib>

#if CC_TARGET_PLATFORM != CC_PLATFORM_WIN32
#define USE_AUDIO_ENGINE 1
#endif

#if USE_AUDIO_ENGINE
#include "audio/include/AudioEngine.h"
#endif

USING_NS_CC;

static cocos2d::Size designResolutionSize = cocos2d::Size(480, 320);
static cocos2d::Size smallResolutionSize = cocos2d::Size(480, 320);
static cocos2d::Size mediumResolutionSize = cocos2d::Size(1024, 768);
static cocos2d::Size largeResolutionSize = cocos2d::Size(2048, 1536);

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
namespace {
struct WindowPlacement {
    int x = 0, y = 0, width = 0, height = 0;
    bool maximized = false;
};

// 给标题栏和任务栏留出空间，游戏内容始终按原来的 4:3 显示。
void FitKitchenWindow(GLViewImpl* view, const Size& design) {
    auto* monitor = glfwGetPrimaryMonitor();
    if (!monitor) return;
    auto* window = view->getWindow();
    int x, y, w, h, left, top, right, bottom;
    glfwGetMonitorWorkarea(monitor, &x, &y, &w, &h);
    glfwGetWindowFrameSize(window, &left, &top, &right, &bottom);
    const int usableWidth = w - left - right;
    const int usableHeight = h - top - bottom;
    if (usableWidth <= 0 || usableHeight <= 0) return;
    float scale = 0.94f * (std::min)(usableWidth / design.width,
                                          usableHeight / design.height);
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
    // Avoid a second resize before the macOS view has its design resolution.
    scale = (std::min)(1.0f, scale);
#endif
    const int width = static_cast<int>(design.width * scale);
    const int height = static_cast<int>(design.height * scale);
    int currentWidth, currentHeight;
    glfwGetWindowSize(window, &currentWidth, &currentHeight);
    if (width != currentWidth || height != currentHeight) {
        view->setFrameSize(static_cast<float>(width), static_cast<float>(height));
    }
    glfwSetWindowPos(window, x + left + (usableWidth - width) / 2,
                     y + top + (usableHeight - height) / 2);
}

// 切换场景后 F11 也能用。退出全屏时恢复原来的大小、位置和最大化状态。
void BindFullscreen(GLViewImpl* view) {
    auto* keys = EventListenerKeyboard::create();

    auto* events = Director::getInstance()->getEventDispatcher();
    keys->onKeyReleased = [events](EventKeyboard::KeyCode key, Event*) {
        if (key == EventKeyboard::KeyCode::KEY_F11)
            events->dispatchCustomEvent(kitchen::kToggleFullscreen);
    };
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
    events->addCustomEventListener(Director::EVENT_RESET, [](EventCustom*) {
        kitchen::FinishKitchenFrames();
    });
    events->addCustomEventListener(kitchen::kToggleFullscreen, [](EventCustom*) {
        kitchen::ToggleKitchenFullscreen();
    });
#else
    WindowPlacement saved;
    events->addCustomEventListener(kitchen::kToggleFullscreen,
                                   [view, saved](EventCustom*) mutable {
        auto* window = view->getWindow();
        // 切换时系统会连续报告几个临时尺寸，只让引擎处理最后一次。
        auto resize = glfwSetWindowSizeCallback(window, nullptr);
        auto framebuffer = glfwSetFramebufferSizeCallback(window, nullptr);
        if (!view->isFullscreen()) {
            saved.maximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_TRUE;
            if (saved.maximized) glfwRestoreWindow(window);
            glfwGetWindowPos(window, &saved.x, &saved.y);
            glfwGetWindowSize(window, &saved.width, &saved.height);
            view->setFullscreen();
        } else {
            view->setWindowed(saved.width, saved.height);
            glfwSetWindowPos(window, saved.x, saved.y);
            if (saved.maximized) glfwMaximizeWindow(window);
        }
        glfwSetFramebufferSizeCallback(window, framebuffer);
        glfwSetWindowSizeCallback(window, resize);
        int width, height;
        glfwGetWindowSize(window, &width, &height);
        if (resize) resize(window, width, height);
    });
#endif
    events->addEventListenerWithFixedPriority(keys, -1);
}
}  // namespace
#endif

AppDelegate::AppDelegate()
{
}

AppDelegate::~AppDelegate() 
{
    kitchen::StopBackgroundMusic();
#if USE_AUDIO_ENGINE
    AudioEngine::end();
#endif
}

// if you want a different context, modify the value of glContextAttrs
// it will affect all platforms
void AppDelegate::initGLContextAttrs()
{
    // set OpenGL context attributes: red,green,blue,alpha,depth,stencil,multisamplesCount
    GLContextAttrs glContextAttrs = {8, 8, 8, 8, 24, 8, 0};

    GLView::setGLContextAttrs(glContextAttrs);
}

// if you want to use the package manager to install more packages,  
// don't modify or remove this function
static int register_all_packages()
{
    return 0; //flag for packages manager
}

bool AppDelegate::applicationDidFinishLaunching() {
    const bool review_motion = std::getenv("KITCHEN_MOTION_REVIEW") != nullptr;
    const bool review_input = std::getenv("KITCHEN_INPUT_PROBE") != nullptr;
    const bool show_kitchen = review_motion || !review_input;
    const Size resolution = show_kitchen ? Size(960, 720) : designResolutionSize;

    // initialize director
    auto director = Director::getInstance();
    auto glview = director->getOpenGLView();
    if(!glview) {
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32) || (CC_TARGET_PLATFORM == CC_PLATFORM_MAC) || (CC_TARGET_PLATFORM == CC_PLATFORM_LINUX)
        auto* desktop = GLViewImpl::createWithRect(
            show_kitchen ? "KitchenGame" : "KitchenGame - P1 P2 Input Test",
            cocos2d::Rect(0, 0, resolution.width, resolution.height), 1.0f, show_kitchen);
        if (!desktop) return false;
        if (show_kitchen) {
            FitKitchenWindow(desktop, resolution);
            BindFullscreen(desktop);
        }
        glview = desktop;
#else
        glview = GLViewImpl::create("KitchenGame");
#endif
        director->setOpenGLView(glview);
    }

    // turn on display FPS
    director->setDisplayStats(!show_kitchen);

    // set FPS. the default value is 1.0/60 if you don't call this
    director->setAnimationInterval(1.0f / 60);

    // Set the design resolution
    glview->setDesignResolutionSize(resolution.width, resolution.height,
                                    ResolutionPolicy::SHOW_ALL);
    auto frameSize = glview->getFrameSize();
    // if the frame's height is larger than the height of medium size.
    if (frameSize.height > mediumResolutionSize.height)
    {        
        director->setContentScaleFactor(MIN(largeResolutionSize.height/resolution.height, largeResolutionSize.width/resolution.width));
    }
    // if the frame's height is larger than the height of small size.
    else if (frameSize.height > smallResolutionSize.height)
    {        
        director->setContentScaleFactor(MIN(mediumResolutionSize.height/resolution.height, mediumResolutionSize.width/resolution.width));
    }
    // if the frame's height is smaller than the height of medium size.
    else
    {        
        director->setContentScaleFactor(MIN(smallResolutionSize.height/resolution.height, smallResolutionSize.width/resolution.width));
    }

    register_all_packages();

    Scene* scene = nullptr;
    if (!show_kitchen) {
        scene = HelloWorld::createScene();
        kitchen::AttachInputProbe(scene);
    } else {
        // 保留 A 的指定关卡入口，日常启动从关卡目录选择。
        const char* requested = std::getenv("KITCHEN_REVIEW_LEVEL");
        if (requested) {
            for (const auto& level : kitchen::ReviewLevels()) {
                if (std::string(requested) == level.id) {
                    scene = kitchen::CreateKitchenScene(level);
                    break;
                }
            }
        } else if (review_motion) {
            scene = kitchen::CreateKitchenScene(kitchen::ReviewLevels().front());
        }
        if (!scene) scene = kitchen::CreateLevelMenu();
    }
    director->runWithScene(scene);
    if (show_kitchen) kitchen::SetBackgroundMusicVolume(kitchen::GameVolume());

    return true;
}

// This function will be called when the app is inactive. Note, when receiving a phone call it is invoked.
void AppDelegate::applicationDidEnterBackground() {
    Director::getInstance()->stopAnimation();
    kitchen::PauseBackgroundMusic(true);

#if USE_AUDIO_ENGINE
    AudioEngine::pauseAll();
#endif
}

// this function will be called when the app is active again
void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();
    kitchen::PauseBackgroundMusic(false);

#if USE_AUDIO_ENGINE
    AudioEngine::resumeAll();
#endif
}
