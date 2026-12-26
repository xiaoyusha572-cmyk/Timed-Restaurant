// 这是早期测试按键和炉子计时的场景
#include "HelloWorldScene.h"
#include <memory>

USING_NS_CC;

Scene *HelloWorld::createScene() { return HelloWorld::create(); }

// 图片或字体没加载成功时，打印出缺少的文件名
static void problemLoading(const char *filename) {
  printf("Error while loading: %s\n", filename);
  printf("Depending on how you compiled you might have to add 'Resources/' in "
         "front of filenames in HelloWorldScene.cpp\n");
}

bool HelloWorld::init() {
  if (!Scene::init()) {
    return false;
  }

  auto visibleSize = Director::getInstance()->getVisibleSize();
  Vec2 origin = Director::getInstance()->getVisibleOrigin();

  // 在窗口右下角放一个退出按钮
  auto closeItem =
      MenuItemImage::create("CloseNormal.png", "CloseSelected.png",
                            CC_CALLBACK_1(HelloWorld::menuCloseCallback, this));

  if (closeItem == nullptr || closeItem->getContentSize().width <= 0 ||
      closeItem->getContentSize().height <= 0) {
    problemLoading("'CloseNormal.png' and 'CloseSelected.png'");
  } else {
    float x =
        origin.x + visibleSize.width - closeItem->getContentSize().width / 2;
    float y = origin.y + closeItem->getContentSize().height / 2;
    closeItem->setPosition(Vec2(x, y));
  }

  auto menu = Menu::create(closeItem, NULL);
  menu->setPosition(Vec2::ZERO);
  this->addChild(menu, 1);

  // 炉子的状态显示在屏幕中间

  auto label =
      Label::createWithTTF("Stove: Empty", "fonts/Marker Felt.ttf", 24);
  if (label == nullptr) {
    problemLoading("'fonts/Marker Felt.ttf'");
  } else {
    label->setPosition(
        Vec2(origin.x + visibleSize.width / 2,
             origin.y + visibleSize.height - label->getContentSize().height));

    this->addChild(label, 1);
    struct Stove {
      enum class Stage { Empty, Cooking, Cooked, Burned };
      Stage stage = Stage::Empty;
      float elapsed = 0.0f;
    };

    using Stage = Stove::Stage;
    auto stove = std::make_shared<Stove>();

    // 加热满三秒就能装盘，再等三秒就会烤焦
    auto advanceHeat = [stove, label](float dt) {
      if (stove->stage != Stage::Cooking && stove->stage != Stage::Cooked) {
        return;
      }
      stove->elapsed += dt;

      // 一帧可能跨过两个时间点，所以先判断有没有烤焦
      if (stove->elapsed >= 6.0f) {
        stove->stage = Stage::Burned;
        label->setString("Burned! Press 2 to discard");
      } else if (stove->elapsed >= 3.0f && stove->stage == Stage::Cooking) {
        stove->stage = Stage::Cooked;
        label->setString("Cooked! Press 2 to plate");
      }
    };
    this->schedule(advanceHeat, "stove-demo-timer");

    // 松开数字键 1 开始加热，松开 2 处理炉里的食物
    using Key = EventKeyboard::KeyCode;
    auto keyboard = EventListenerKeyboard::create();
    keyboard->onKeyReleased = [stove, label](Key key, Event *) {
      if (key == Key::KEY_1) {
        if (stove->stage == Stage::Empty) {
          stove->elapsed = 0.0f;
          stove->stage = Stage::Cooking;
          label->setString("Cooking...");
        } else {
          label->setString("Stove is occupied");
        }
        return;
      }

      if (key != Key::KEY_2) {
        return;
      }

      switch (stove->stage) {
      case Stage::Empty:
        label->setString("Stove: Empty");
        break;
      case Stage::Cooking:
        label->setString("Still cooking!");
        break;
      case Stage::Cooked:
        stove->stage = Stage::Empty;
        label->setString("Plated! Press 1");
        break;
      case Stage::Burned:
        stove->stage = Stage::Empty;
        label->setString("Burned food discarded");
        break;
      }
    };
    this->getEventDispatcher()->addEventListenerWithSceneGraphPriority(keyboard,
                                                                       this);
  }

  // 测试背景放在文字和按钮下面
  auto sprite = Sprite::create("HelloWorld.png");
  if (sprite == nullptr) {
    problemLoading("'HelloWorld.png'");
  } else {
    sprite->setPosition(Vec2(visibleSize.width / 2 + origin.x,
                             visibleSize.height / 2 + origin.y));

    this->addChild(sprite, 0);
  }
  return true;
}

void HelloWorld::menuCloseCallback(Ref *pSender) {
  Director::getInstance()->end();

}

// 模板版权和许可见 licenses/LICENSE_cocos2d-x-template.txt
