# Opt-in for the macOS integration build. Cocos sets its own default to C++11.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  cmake_language(DEFER CALL set_property TARGET KitchenGame PROPERTY CXX_STANDARD 14)
endif()
