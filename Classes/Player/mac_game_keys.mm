#include "Player/mac_game_keys.h"

#include <bitset>
#include "renderer/backend/metal/DeviceMTL.h"

#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <objc/runtime.h>

namespace kitchen {
namespace {
using Key = cocos2d::EventKeyboard::KeyCode;
struct Binding {
  unsigned short physical;
  Key action;
};

constexpr Binding kGameKeys[] = {
    {kVK_ANSI_M, Key::KEY_M},
    {kVK_ANSI_A, Key::KEY_A}, {kVK_ANSI_D, Key::KEY_D},
    {kVK_ANSI_W, Key::KEY_W}, {kVK_ANSI_S, Key::KEY_S},
    {kVK_ANSI_E, Key::KEY_E}, {kVK_ANSI_P, Key::KEY_P},
    {kVK_ANSI_R, Key::KEY_R}, {kVK_ANSI_Slash, Key::KEY_SLASH},
    {kVK_LeftArrow, Key::KEY_LEFT_ARROW},
    {kVK_RightArrow, Key::KEY_RIGHT_ARROW},
    {kVK_UpArrow, Key::KEY_UP_ARROW},
    {kVK_DownArrow, Key::KEY_DOWN_ARROW},
    {kVK_Escape, Key::KEY_ESCAPE}};
// 关闭游戏视图的文字输入
NSTextInputContext* NoTextInput(id, SEL) {
  return nil;
}

Class KeyViewClass(Class base) {
  // 只改游戏窗口的输入方式，其他窗口仍然可以打字
  static Class subclass = [base]() {
    Class result = objc_allocateClassPair(base, "KitchenKeyboardView", 0);
    if (!result) return static_cast<Class>(Nil);
    class_addMethod(result, @selector(inputContext),
                    reinterpret_cast<IMP>(NoTextInput), "@@:");
    objc_registerClassPair(result);
    return result;
  }();
  return class_getSuperclass(subclass) == base ? subclass : Nil;
}
}

// 在原窗口切换全屏，避免切换时画面被拉宽
void ToggleFullscreen() {
  auto* view = static_cast<cocos2d::GLViewImpl*>(
      cocos2d::Director::getInstance()->getOpenGLView());
  NSWindow* window = view ? view->getCocoaWindow() : nil;
  if (!window || !window.visible || window.miniaturized || !window.screen) return;
  if (window.styleMask & NSWindowStyleMaskFullScreen) {
    [window toggleFullScreen:nil];
    return;
  }
  static bool pending = false;
  if (pending) return;
  pending = true;
  dispatch_async(dispatch_get_main_queue(), ^{
    static bool expanded = false;
    static NSRect original_frame;
    static NSWindowStyleMask original_style;
    static NSApplicationPresentationOptions original_options;
    GLFWwindow* handle = view->getWindow();
    auto resize = glfwSetWindowSizeCallback(handle, nullptr);
    auto pixels = glfwSetFramebufferSizeCallback(handle, nullptr);
    NSView* content = window.contentView;
    [window disableScreenUpdatesUntilFlush];
    if (!expanded) {
      original_frame = window.frame;
      original_style = window.styleMask;
      original_options = NSApp.presentationOptions;
      const NSRect screen = window.screen.frame;
      NSApp.presentationOptions = NSApplicationPresentationAutoHideDock |
                                  NSApplicationPresentationAutoHideMenuBar;
      window.styleMask = NSWindowStyleMaskBorderless;
      [window setFrame:screen display:NO animate:NO];
    } else {
      NSApp.presentationOptions = original_options;
      window.styleMask = original_style;
      [window setFrame:original_frame display:NO animate:NO];
    }
    expanded = !expanded;
    [window makeKeyAndOrderFront:nil];
    [window makeFirstResponder:content];
    glfwSetFramebufferSizeCallback(handle, pixels);
    glfwSetWindowSizeCallback(handle, resize);
    int width, height;
    glfwGetWindowSize(handle, &width, &height);
    if (resize) resize(handle, width, height);
    [window displayIfNeeded];
    pending = false;
  });
}

// 退出前等绘制结束，防止回调访问已经释放的资源
void WaitForFrames() {
#ifdef CC_USE_METAL
  auto* device = static_cast<cocos2d::backend::DeviceMTL*>(
      cocos2d::backend::Device::getInstance());
  id<MTLCommandQueue> queue = device->getMTLCommandQueue();
  id<MTLCommandBuffer> fence = [queue commandBuffer];
  [fence commit];
  [fence waitUntilCompleted];
#endif
}

void InstallGameKeys(cocos2d::Scene* scene,
                     std::function<void(Key, bool)> handle,
                     std::function<void()> clear) {
  auto* gl_view = cocos2d::Director::getInstance()->getOpenGLView();
  NSWindow* window = gl_view ? gl_view->getCocoaWindow() : nil;
  if (!window) return;
  NSView* view = window.contentView;
  Class original = view ? object_getClass(view) : Nil;
  Class keyboard_view = original ? KeyViewClass(original) : Nil;
  if (keyboard_view) {
    [[view inputContext] discardMarkedText];
    object_setClass(view, keyboard_view);
  }
  // 游戏按键先交给场景处理，避免输入法截走按键
  __block std::bitset<128> held;
  id monitor = [NSEvent
      addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown | NSEventMaskKeyUp
      handler:^NSEvent*(NSEvent* event) {
        if (event.window != window || !window.isKeyWindow) return event;
        const bool down = event.type == NSEventTypeKeyDown;
        const auto shortcuts = NSEventModifierFlagCommand |
                               NSEventModifierFlagControl |
                               NSEventModifierFlagOption;
        if (down && (event.modifierFlags & shortcuts)) return event;
        for (const auto& binding : kGameKeys) {
          if (event.keyCode != binding.physical) continue;
          if (down && event.isARepeat) return nil;
          if (held.test(binding.physical) != down) {
            held.set(binding.physical, down);
            handle(binding.action, down);
          }
          return nil;
        }
        return event;
      }];
  // 窗口失去焦点时清空按键状态
  auto* center = [NSNotificationCenter defaultCenter];
  id observer = [center addObserverForName:NSWindowDidResignKeyNotification
                                   object:window
                                    queue:nil
                               usingBlock:^(NSNotification*) {
                                 held.reset();
                                 clear();
                               }];
  // 离开场景时恢复原来的输入方式，移除本次监听
  const auto previous = scene->getOnExitCallback();
  scene->setOnExitCallback([monitor, center, observer, previous, view, original, keyboard_view]() {
    if (keyboard_view && object_getClass(view) == keyboard_view)
      object_setClass(view, original);
    [NSEvent removeMonitor:monitor];
    [center removeObserver:observer];
    if (previous) previous();
  });
}
}
