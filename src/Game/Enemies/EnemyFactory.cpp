#include "Game/Enemies/EnemyFactory.h"
#include "Game/Enemies/Boss/InkTiger.h"
#include "Game/Enemies/Boss/InkPainter.h"
#include "Game/Enemies/InkRaider.h"
#include "Game/Enemies/Crow.h"
#include "Game/Enemies/ShieldGuardian.h"
#include <stdexcept>

std::unique_ptr<Enemy> EnemyFactory::Create(EnemyType type, const EnemyResources& resources, const EnemyList& room)
{
    switch (type)
    {
    case EnemyType::Grunt: return std::make_unique<Enemy>(resources);
    case EnemyType::Guardian: return std::make_unique<ShieldGuardian>(resources);
    case EnemyType::Crow: return std::make_unique<Crow>(resources);
    case EnemyType::Tiger: return std::make_unique<InkTiger>(resources);
    case EnemyType::Painter: return std::make_unique<InkPainter>(resources);
    case EnemyType::Archer:
    case EnemyType::Shaman:
    case EnemyType::Bomber:
        return std::make_unique<InkRaider>(resources, type, room);
    case EnemyType::Spitter:
    case EnemyType::Disciple:
        return std::make_unique<InkEnemy>(resources, type);
    }
    throw std::invalid_argument("Unknown enemy type");
}
