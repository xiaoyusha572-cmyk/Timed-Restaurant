#include "Player/mac_game_keys.h"

#include <bitset>

#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <IOKit/hidsystem/IOLLEvent.h>

namespace kitchen {
namespace {
using Key = cocos2d::EventKeyboard::KeyCode;
struct Binding {
  unsigned short physical;
  Key action;
};

constexpr Binding kGameKeys[] = {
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
}  // namespace

void InstallGameKeys(cocos2d::Scene* scene,
                     std::function<void(Key, bool)> handle,
                     std::function<void()> clear) {
  NSWindow* window = (NSWindow*)cocos2d::Director::getInstance()
                         ->getOpenGLView()->getCocoaWindow();
  if (!window) return;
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
  scene->setOnExitCallback([monitor, center, observer, previous]() {
    [NSEvent removeMonitor:monitor];
    [center removeObserver:observer];
    if (previous) previous();
  });
}
}  // namespace kitchen
