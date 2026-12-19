#include "Player/mac_game_keys.h"

#include <bitset>
#include "renderer/backend/metal/DeviceMTL.h"

#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <IOKit/hidsystem/IOLLEvent.h>
#import <objc/runtime.h>

namespace kitchen {
namespace {
using Key = cocos2d::EventKeyboard::KeyCode;
struct Binding {
  unsigned short physical;
  Key action;
};

constexpr Binding kGameKeys[] = {
    {kVK_ANSI_M, Key::KEY_M}, {kVK_ANSI_V, Key::KEY_V},
    {kVK_ANSI_A, Key::KEY_A}, {kVK_ANSI_D, Key::KEY_D},
    {kVK_ANSI_W, Key::KEY_W}, {kVK_ANSI_S, Key::KEY_S},
    {kVK_ANSI_E, Key::KEY_E}, {kVK_ANSI_P, Key::KEY_P},
    {kVK_ANSI_R, Key::KEY_R}, {kVK_ANSI_I, Key::KEY_I},
    {kVK_ANSI_J, Key::KEY_J}, {kVK_ANSI_K, Key::KEY_K},
    {kVK_ANSI_L, Key::KEY_L}, {kVK_ANSI_U, Key::KEY_U},
    {kVK_LeftArrow, Key::KEY_LEFT_ARROW},
    {kVK_RightArrow, Key::KEY_RIGHT_ARROW},
    {kVK_UpArrow, Key::KEY_UP_ARROW},
    {kVK_DownArrow, Key::KEY_DOWN_ARROW},
    {kVK_Tab, Key::KEY_TAB}, {kVK_Escape, Key::KEY_ESCAPE}};
NSTextInputContext* NoTextInputContext(id, SEL) {
  return nil;
}

Class GameInputViewClass(Class base) {
  // Limit the override to the game's view instance, without changing GLFW.
  static Class subclass = [base]() {
    Class result = objc_allocateClassPair(base, "KitchenKeyboardView", 0);
    if (!result) return static_cast<Class>(Nil);
    class_addMethod(result, @selector(inputContext),
                    reinterpret_cast<IMP>(NoTextInputContext), "@@:");
    objc_registerClassPair(result);
    return result;
  }();
  return class_getSuperclass(subclass) == base ? subclass : Nil;
}
}  // namespace

// Use the existing window on the same Space. AppKit's native full-screen
// transition stretches a snapshot before Cocos applies its 4:3 viewport.
void ToggleKitchenFullscreen() {
  auto* view = static_cast<cocos2d::GLViewImpl*>(
      cocos2d::Director::getInstance()->getOpenGLView());
  NSWindow* window = (NSWindow*)view->getCocoaWindow();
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
    static NSRect originalFrame;
    static NSWindowStyleMask originalStyle;
    static NSApplicationPresentationOptions originalOptions;
    GLFWwindow* handle = view->getWindow();
    auto resize = glfwSetWindowSizeCallback(handle, nullptr);
    auto pixels = glfwSetFramebufferSizeCallback(handle, nullptr);
    NSView* content = window.contentView;
    [window disableScreenUpdatesUntilFlush];
    if (!expanded) {
      originalFrame = window.frame;
      originalStyle = window.styleMask;
      originalOptions = NSApp.presentationOptions;
      const NSRect screen = window.screen.frame;
      NSApp.presentationOptions = NSApplicationPresentationAutoHideDock |
                                  NSApplicationPresentationAutoHideMenuBar;
      window.styleMask = NSWindowStyleMaskBorderless;
      [window setFrame:screen display:NO animate:NO];
    } else {
      NSApp.presentationOptions = originalOptions;
      window.styleMask = originalStyle;
      [window setFrame:originalFrame display:NO animate:NO];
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

// Drain outstanding frame callbacks before Director destroys Metal state.
// No wait on a normal frame, scene switch, or loss of focus.
void FinishKitchenFrames() {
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
  NSWindow* window = (NSWindow*)cocos2d::Director::getInstance()
                         ->getOpenGLView()->getCocoaWindow();
  if (!window) return;
  NSView* view = window.contentView;
  Class original = view ? object_getClass(view) : Nil;
  Class keyboard_view = original ? GameInputViewClass(original) : Nil;
  if (keyboard_view) {
    [[view inputContext] discardMarkedText];
    object_setClass(view, keyboard_view);
  }
  // Handle gameplay keys before Cocoa can pass them to the input method.
  __block std::bitset<128> held;
  id monitor = [NSEvent
      addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown | NSEventMaskKeyUp |
                                            NSEventMaskFlagsChanged
      handler:^NSEvent*(NSEvent* event) {
        if (event.window != window || !window.isKeyWindow) return event;
        if (event.type == NSEventTypeFlagsChanged) {
          if (event.keyCode != kVK_RightShift) return event;
          // The generic Shift flag is also set when Left Shift is held.
          const bool down =
              (event.modifierFlags & NX_DEVICERSHIFTKEYMASK) != 0;
          if (held.test(kVK_RightShift) != down) {
            held.set(kVK_RightShift, down);
            handle(Key::KEY_RIGHT_SHIFT, down);
          }
          return nil;
        }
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
  auto* center = [NSNotificationCenter defaultCenter];
  id observer = [center addObserverForName:NSWindowDidResignKeyNotification
                                   object:window
                                    queue:nil
                               usingBlock:^(NSNotification*) {
                                 held.reset();
                                 clear();
                               }];
  const auto previous = scene->getOnExitCallback();
  scene->setOnExitCallback([monitor, center, observer, previous, view, original, keyboard_view]() {
    if (keyboard_view && object_getClass(view) == keyboard_view)
      object_setClass(view, original);
    [NSEvent removeMonitor:monitor];
    [center removeObserver:observer];
    if (previous) previous();
  });
}
}  // namespace kitchen
