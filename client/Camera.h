#pragma once

namespace client
{

// Always looks at the board from the same side and at the same slant.
class Camera
{
public:
	Camera();
	~Camera();

	void Run();
	// Looks at a point on the board, from `zoom` away.
	void SetCamera(float zoom, float lookAtX, float lookAtZ);

private:
	float camZoom = 0.0f;
	float camLookAtX = 0.0f;
	float camLookAtZ = 0.0f;
};

}
