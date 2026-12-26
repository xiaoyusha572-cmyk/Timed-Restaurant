// 游戏窗口和启动场景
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

// 按比例缩放窗口，给任务栏和标题栏留出位置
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
    // Mac 上先不放大窗口，避免引擎设置分辨率前又调整一次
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

// 切换场景后仍然可以按 F11 切换全屏
void BindFullscreen(GLViewImpl* view) {
    auto* keys = EventListenerKeyboard::create();

    auto* events = Director::getInstance()->getEventDispatcher();
    keys->onKeyReleased = [events](EventKeyboard::KeyCode key, Event*) {
        if (key == EventKeyboard::KeyCode::KEY_F11)
            events->dispatchCustomEvent(kitchen::kToggleFullscreen);
    };
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
    events->addCustomEventListener(Director::EVENT_RESET, [](EventCustom*) {
        kitchen::WaitForFrames();
    });
    events->addCustomEventListener(kitchen::kToggleFullscreen, [](EventCustom*) {
        kitchen::ToggleFullscreen();
    });
#else
    WindowPlacement saved;
    events->addCustomEventListener(kitchen::kToggleFullscreen,
                                   [view, saved](EventCustom*) mutable {
        auto* window = view->getWindow();
        // 切换时窗口大小会变好几次
        // 等大小稳定后再通知引擎
        auto resize = glfwSetWindowSizeCallback(window, nullptr);
        auto framebuffer = glfwSetFramebufferSizeCallback(window, nullptr);
        if (!view->isFullscreen()) {
            saved.maximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) == GLFW_TRUE;
            if (saved.maximized) glfwRestoreWindow(window);
            glfwGetWindowPos(window, &saved.x, &saved.y);
            glfwGetWindowSize(window, &saved.width, &saved.height);
            view->setFullscreen();
        // 退出全屏时恢复原来的窗口位置和大小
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
}
#endif

AppDelegate::AppDelegate()
{
}

// 退出游戏时先停掉配乐，再释放音频资源
AppDelegate::~AppDelegate() 
{
    kitchen::StopBackgroundMusic();
#if USE_AUDIO_ENGINE
    AudioEngine::end();
#endif
}

// 设置绘图窗口需要的颜色和深度精度
void AppDelegate::initGLContextAttrs()
{
    GLContextAttrs glContextAttrs = {8, 8, 8, 8, 24, 8, 0};

    GLView::setGLContextAttrs(glContextAttrs);
}

// 引擎预留的扩展包入口
static int register_all_packages()
{
    return 0;
}

// 默认打开选关页，调试时可以直接进入指定关卡
bool AppDelegate::applicationDidFinishLaunching() {
    const bool review_motion = std::getenv("KITCHEN_MOTION_REVIEW") != nullptr;
    const bool review_input = std::getenv("KITCHEN_INPUT_PROBE") != nullptr;
    const bool show_kitchen = review_motion || !review_input;
    const Size resolution = show_kitchen ? Size(960, 720) : designResolutionSize;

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

    // 只在按键测试时显示帧率
    director->setDisplayStats(!show_kitchen);

    director->setAnimationInterval(1.0f / 60);

    // 窗口缩放后仍然显示完整的游戏画面
    glview->setDesignResolutionSize(resolution.width, resolution.height,
                                    ResolutionPolicy::SHOW_ALL);
    auto frameSize = glview->getFrameSize();
    // 按窗口高度选择合适的图片缩放比例
    if (frameSize.height > mediumResolutionSize.height)
    {        
        director->setContentScaleFactor(MIN(largeResolutionSize.height/resolution.height, largeResolutionSize.width/resolution.width));
    }
    else if (frameSize.height > smallResolutionSize.height)
    {        
        director->setContentScaleFactor(MIN(mediumResolutionSize.height/resolution.height, mediumResolutionSize.width/resolution.width));
    }
    else
    {        
        director->setContentScaleFactor(MIN(smallResolutionSize.height/resolution.height, smallResolutionSize.width/resolution.width));
    }

    register_all_packages();

    Scene* scene = nullptr;
    // 单独测试按键时，用早期的炉子场景显示输入结果
    if (!show_kitchen) {
        scene = HelloWorld::createScene();
        kitchen::InitSession(scene);
    } else {
        // 如果指定的关卡不存在，就回到选关页
        const char* requested = std::getenv("KITCHEN_REVIEW_LEVEL");
        if (requested) {
            for (const auto& level : kitchen::Levels()) {
                if (std::string(requested) == level.id) {
                    scene = kitchen::CreateKitchenScene(level);
                    break;
                }
            }
        } else if (review_motion) {
            scene = kitchen::CreateKitchenScene(kitchen::Levels().front());
        }
        if (!scene) scene = kitchen::CreateLevelMenu();
    }
    director->runWithScene(scene);
    if (show_kitchen) kitchen::SetBackgroundMusicVolume(kitchen::GameVolume());

    return true;
}

// 切到后台时暂停画面和声音
void AppDelegate::applicationDidEnterBackground() {
    Director::getInstance()->stopAnimation();
    kitchen::PauseBackgroundMusic(true);

#if USE_AUDIO_ENGINE
    AudioEngine::pauseAll();
#endif
}

// 回到前台后继续播放
void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();
    kitchen::PauseBackgroundMusic(false);

#if USE_AUDIO_ENGINE
    AudioEngine::resumeAll();
#endif
}

// 模板版权和许可见 licenses/LICENSE_cocos2d-x-template.txt
