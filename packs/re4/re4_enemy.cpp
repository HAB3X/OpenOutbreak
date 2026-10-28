// The RE4 modules' brains (re4_enemy.h)
#include "re4_enemy.h"

#include "re4_bat.h"
#include "re4_armadura.h"
#include "re4_box.h"
#include "re4_cow.h"
#include "re4_crow.h"
#include "re4_dog.h"
#include "re4_ganado.h"
#include "re4_novistador.h"
#include "re4_snake.h"
#include "re4_spider.h"
#include "re4_plaga.h"
#include "re4_regenerador.h"
#include "re4_math.h"

#include <cmath>

namespace re4
{
float Enemy::Muku(const Vec3& to, float from, float limit) const
{
    return Clamp(Limit(std::atan2(to[0] - place[0], to[2] - place[2]) - from), limit);
}


void Enemy::SetMotion(World& world, int number, int sequence, int blend, std::uint32_t flags, int frame)
{
    const Motion* m = world.MotionOf(number);
    const Sequence* s = sequence == NoSequence ? nullptr : world.SequenceOf(sequence);
    motion.Set(m, s, blend, flags, frame);
}


std::uint16_t Enemy::Move()
{
    // MotionMove: the motion's root travel, turned by the facing, moves it (MotionAddSpeed); its root turn turns it
    Vec3 travel;
    float turn;
    std::uint16_t state = motion.Move(travel, turn);
    for (float& v : travel)
        v *= m_travelScale;
    Vec3 t = Turned(travel, facing);
    for (int i = 0; i < 3; i++)
        m_travel[i] += t[i];
    facing = Limit(facing + turn);
    m_looped = (state & (Looped | LoopedBack)) != 0;
    return state & (Ended | EndedBack);
}


std::uint16_t Enemy::CatchMove(World& world)
{
    // EmCatchMotionMove (0.3 of the turn, 0.2 of the place a frame): it follows the player as he was moved, closes the rest of
    // the way to where the hold puts it, moves by its motion facing the player, and turns 0.3 of what is left toward him
    Vec3 player = world.PlayerPlace();
    for (int i : {0, 2})
    {
        m_travel[i] += player[i] - m_targetLast[i];
        float step = m_catchAdjust[i] * 0.2f;
        m_travel[i] += step;
        m_catchAdjust[i] -= step;
    }
    m_targetLast = player;
    float ry = facing;
    facing = Limit(ry + m_catchTurn);
    std::uint16_t ended = Move();
    float turn = m_catchTurn * 0.3f;
    m_catchTurn -= turn;
    facing = Limit(ry + turn);
    // and the player the same toward it: its move this frame, his share of the closing, his turn
    Vec3 by{m_travel[0], 0.0f, m_travel[2]};
    for (int i : {0, 2})
    {
        float step = m_playerAdjust[i] * 0.2f;
        by[i] += step;
        m_playerAdjust[i] -= step;
    }
    float playerTurn = m_playerTurn * 0.3f;
    m_playerTurn -= playerTurn;
    world.MovePlayer(by, Limit(world.PlayerFacing() + playerTurn));
    m_targetLast = {player[0] + by[0], player[1], player[2] + by[2]};
    return ended;
}


void Enemy::HoldPlayer(World& world, float ang, float x, float z, World::HeldMotion held)
{
    // EmCatchPLSet (mode 2): each turns to face the other (the player then by `ang` more), it to stand at (x, z) in the
    // player's frame, each closing half of the way
    Vec3 player = world.PlayerPlace();
    float playerFacing = world.PlayerFacing();
    m_catchTurn = Muku(player, facing, Pi);
    float toGanado = Limit(std::atan2(place[0] - player[0], place[2] - player[2]) - playerFacing);
    m_playerTurn = Limit(toGanado + ang);
    Vec3 p = Turned({x, 0.0f, z}, playerFacing + m_playerTurn);
    for (int i : {0, 2})
    {
        float d = (player[i] + p[i] - place[i]) * 0.5f;
        m_catchAdjust[i] = d;
        m_playerAdjust[i] = -d;
    }
    m_targetLast = player;
    world.HoldPlayer(held);
}


std::unique_ptr<Enemy> MakeEnemy(const std::string& module, int type, int hp, std::uint32_t setNumber)
{
    if (module == "em10")
        return std::make_unique<Ganado>(type, hp, setNumber);
    if (module == "em22")
        return std::make_unique<Colmillo>(type, hp, setNumber);
    if (module == "em23")
        return std::make_unique<Crow>(type, hp, setNumber);
    if (module == "em29")
        return std::make_unique<Bat>(type, hp, setNumber);
    if (module == "em24")
        return std::make_unique<Snake>(type, hp, setNumber);
    if (module == "em2d")
        return std::make_unique<Novistador>(type, hp, setNumber);
    if (module == "em3c")
        return std::make_unique<Armadura>(type, hp, setNumber);
    if (module == "em2e")
        return std::make_unique<Spider>(type, hp, setNumber);
    if (module == "em26")
        return std::make_unique<Cow>(type, hp, setNumber);
    // RE4's breakable boxes, by their etc ids: SetBox's box types (EtcModel.cpp's Et01, Et02, Et11, Et1e)
    if (module == "et01")
        return std::make_unique<Box>(0, hp);
    if (module == "et02")
        return std::make_unique<Box>(1, hp);
    if (module == "et11")
        return std::make_unique<Box>(3, hp);
    if (module == "et1e")
        return std::make_unique<Box>(5, hp);
    if (module == "em25")
        return std::make_unique<Plaga>(type, hp);
    if (module == "em36")
        return std::make_unique<Regenerador>(type, hp);
    return nullptr;
}

int SceneIdle(const std::string& module)
{
    if (module == "em22")
        return 0x07;      // em22_R1_Wait's
    if (module == "em23")
        return 0x09;      // em23WaitMotion's first
    if (module == "em36")
        return 0x26;      // em36_R1_Wait's
    if (module == "em29")
        return 0x07;      // em29_R1_WaitLand's
    if (module == "em24")
        return 0x0F;      // coiled, em24_R0_Init's
    if (module == "em2d")
        return 0x46;      // crouched, em2dInitRtnSet's
    if (module == "em3c")
        return 0x10;      // standing, em3c_R0_Init's
    if (module == "em2e")
        return NoSceneMotion;     // no motions: its legs swung by its brain
    if (module == "em26")
        return 0x08;      // chewing, em26_R0_Init's
    if (module.rfind("et", 0) == 0)
        return NoSceneMotion;
    return -1;
}
}  // namespace re4
