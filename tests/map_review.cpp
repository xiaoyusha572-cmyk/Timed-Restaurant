#include <iostream>
#include <string>

#include "Map/KitchenMap.h"
using kitchen::Cell;
using kitchen::KitchenMap;
using kitchen::MoveResult;
// 画一张小地图，按键试着把烤炉移到不同的格子
int main() {
  auto m = KitchenMap::Create(3, 2, {0, 7, -1, 0, 0, 0}, {{{0, 0}, {0, 1}}});
  if (!m) return 1;
  for (std::string key;;) {
    for (int y = 1; y >= 0; --y) {
      std::cout << "y=" << y << "   ";
      for (int x = 0; x < 3; ++x) {
        Cell c{x, y};
        bool station = m->StationAt(c) == 7;
        std::cout << (c == m->Spawn(0)   ? "P1"
                      : c == m->Spawn(1) ? "P2"
                      : station          ? "S7"
                      : m->Walkable(c)   ? ".."
                                         : "##")
                  << "   ";
      }
      std::cout << "\n";
    }
    std::cout
        << "      x=0  x=1  x=2\n1 移到右上空格 | 2 移到 P1 | 3 移到墙 | 4 "
           "移出地图 | 5 移回起点 | q 退出\n输入数字并回车："
        << std::flush;
    if (!std::getline(std::cin, key) || key == "q") break;
    if (key.size() != 1 || key[0] < '1' || key[0] > '5') continue;
    Cell targets[] = {{2, 1}, {0, 0}, {2, 0}, {3, 0}, {1, 0}};
    auto result =
        m->MoveStation(7, targets[key[0] - '1'], {m->Spawn(0), m->Spawn(1)});
    std::cout << (result == MoveResult::Ok              ? "移动成功"
                  : result == MoveResult::PlayerPresent ? "拒绝：玩家占用"
                  : result == MoveResult::Outside       ? "拒绝：超出边界"
                                                        : "拒绝：格子被阻挡")
              << "\n";
  }
}
