#include <cmath>

#include "Camera.h"
#include "renderer.h"
using namespace std;

namespace client
{

const float SLANT = 3 * 3.14159f / 8;	//how far above the board, as an angle: a quarter turn would be straight down

Camera::Camera()
{
}

Camera::~Camera()
{
}

void Camera::Run()
{
	AdjustCamera(0.0f, sin(SLANT) * camZoom, cos(SLANT) * camZoom, camLookAtX, camLookAtZ);
}

void Camera::SetCamera(float zoom, float lookAtX, float lookAtZ)
{
	camZoom = zoom;
	camLookAtX = lookAtX;
	camLookAtZ = lookAtZ;
	Run();
}
}
