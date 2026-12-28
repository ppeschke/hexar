#include "turret.h"
using namespace std;

namespace client
{

turret::turret(float _x, float _y, float _z, float _scale, color _c, MODEL* _m, int _i, int _p) : rotator(_x, _y, _z, _scale, _c, _m, _i, _p)
{
}

turret::~turret()
{
}
}
