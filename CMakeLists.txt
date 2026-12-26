cmake_minimum_required(VERSION 3.6)

set(APP_NAME KitchenGame)

project(${APP_NAME})

if(XCODE)
    if(NOT DEFINED CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET)
        SET (CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET 8.0)
    endif()
endif()

if(NOT DEFINED BUILD_ENGINE_DONE)
    set(COCOS2DX_ROOT_PATH "" CACHE PATH "Path to Cocos2d-x 4.0")
    set(CMAKE_MODULE_PATH ${COCOS2DX_ROOT_PATH}/cmake/Modules/)

    include(CocosBuildSet)
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)
endif()

# 游戏用到的源码和资源目录
set(GAME_SOURCE)
set(GAME_HEADER)

set(GAME_RES_FOLDER
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
    )
if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

# 各个平台共用的源文件和头文件
list(APPEND GAME_SOURCE
     Classes/AppDelegate.cpp
     Classes/FoodStation/station_feedback.cpp
     Classes/Map/layout_view.cpp
     Classes/Player/InputProbe.cpp
     Classes/Player/kitchen_view.cpp
     Classes/Player/station_actions.cpp
     Classes/OrderFlow/round_hud.cpp
     Classes/OrderFlow/level_scenes.cpp
     Classes/OrderFlow/level_editor_scene.cpp
     Classes/HelloWorldScene.cpp
     Classes/OrderFlow/order_flow.cpp
     )
list(APPEND GAME_HEADER
     Classes/AppDelegate.h
     Classes/FoodStation/station_feedback.h
     Classes/Map/layout_view.h
     Classes/Player/player_controls.h
     Classes/Player/kitchen_view.h
     Classes/Player/station_actions.h
     Classes/HelloWorldScene.h
     Classes/OrderFlow/kitchen_round.h
     Classes/OrderFlow/round_hud.h
     Classes/OrderFlow/level_scenes.h
     Classes/OrderFlow/order_flow.h
     )

if(ANDROID)
    # Android 的库名要和清单文件里的配置一致
    set(APP_NAME MyGame)
    list(APPEND GAME_SOURCE
         proj.android/app/jni/hellocpp/main.cpp
         )
elseif(LINUX)
    list(APPEND GAME_SOURCE
         proj.linux/main.cpp
         )
elseif(WINDOWS)
    list(APPEND GAME_HEADER
         proj.win32/main.h
         proj.win32/resource.h
         )
    list(APPEND GAME_SOURCE
         proj.win32/main.cpp
         proj.win32/game.rc
         ${common_res_files}
         )
elseif(APPLE)
    if(IOS)
        list(APPEND GAME_HEADER
             proj.ios_mac/ios/AppController.h
             proj.ios_mac/ios/RootViewController.h
             )
        set(APP_UI_RES
            proj.ios_mac/ios/LaunchScreen.storyboard
            proj.ios_mac/ios/LaunchScreenBackground.png
            proj.ios_mac/ios/Images.xcassets
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/ios/main.m
             proj.ios_mac/ios/AppController.mm
             proj.ios_mac/ios/RootViewController.mm
             proj.ios_mac/ios/Prefix.pch
             ${APP_UI_RES}
             )
    elseif(MACOSX)
        set(APP_UI_RES
            proj.ios_mac/mac/Icon.icns
            proj.ios_mac/mac/Info.plist
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/mac/main.cpp
             Classes/Player/mac_game_keys.mm
             proj.ios_mac/mac/Prefix.pch
             ${APP_UI_RES}
             )
    endif()
    list(APPEND GAME_SOURCE ${common_res_files})
endif()

# 编译选项和需要链接的库
set(all_code_files
    ${GAME_HEADER}
    ${GAME_SOURCE}
    )
if(NOT ANDROID)
    add_executable(${APP_NAME} ${all_code_files})
else()
    add_library(${APP_NAME} SHARED ${all_code_files})
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos/platform/android ${ENGINE_BINARY_PATH}/cocos/platform)
    target_link_libraries(${APP_NAME} -Wl,--whole-archive cpp_android_spec -Wl,--no-whole-archive)
endif()

target_sources(${APP_NAME} PRIVATE
    Classes/background_music.cpp
    Classes/background_music.h
    Classes/FoodStation/food_station.cpp
    Classes/FoodStation/food_station.h
)
target_link_libraries(${APP_NAME} cocos2d)
if(WIN32)
    target_link_libraries(${APP_NAME} imm32)
endif()
if(MSVC)
    target_compile_options(${APP_NAME} PRIVATE /utf-8)
endif()
target_include_directories(${APP_NAME}
        PRIVATE Classes
        PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include/
)

# 把资源复制到游戏的运行目录
setup_cocos_app_config(${APP_NAME})
if(APPLE)
    set_target_properties(${APP_NAME} PROPERTIES RESOURCE "${APP_UI_RES}")

    if(MACOSX)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/mac/Info.plist")
    elseif(IOS)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/ios/Info.plist")
        set_xcode_property(${APP_NAME} ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
    endif()

    # 在 Xcode 中签名时填写开发团队编号
    #set_xcode_property(${APP_NAME} DEVELOPMENT_TEAM "GRLXXXX2K9")
elseif(WINDOWS)
    cocos_copy_target_dll(${APP_NAME})
endif()

if(LINUX OR WINDOWS)
    cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
    cocos_copy_target_res(${APP_NAME} LINK_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
endif()

option(TIMED_RESTAURANT_BUILD_FOOD_TESTS "Build food station and order contract tests" OFF)
if(TIMED_RESTAURANT_BUILD_FOOD_TESTS)
    enable_testing()
    foreach(contract station_test order_test route_test)
        add_executable(${contract}
            tests/${contract}.cpp
            Classes/FoodStation/food_station.cpp
            Classes/OrderFlow/order_flow.cpp
        )
        target_include_directories(${contract} PRIVATE Classes)
        target_compile_features(${contract} PRIVATE cxx_std_11)
        if(contract STREQUAL "route_test")
            target_sources(${contract} PRIVATE Classes/Player/station_actions.cpp)
            target_compile_features(${contract} PRIVATE cxx_std_14)
        endif()
        if(MSVC)
            target_compile_options(${contract} PRIVATE /utf-8)
        endif()
        add_test(NAME ${contract} COMMAND ${contract})
    endforeach()
endif()

# 构建模板的版权和许可见 licenses/LICENSE_cocos2d-x-template.txt
