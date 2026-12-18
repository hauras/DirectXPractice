#pragma once
#include "Game/Enemies/Enemy.h"
#include "Game/Enemies/EnemyType.h"

namespace EnemyFactory
{
    std::unique_ptr<Enemy> Create(EnemyType type, const EnemyResources& resources, const EnemyList& room);
}
