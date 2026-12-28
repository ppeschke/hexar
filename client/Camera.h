#pragma once

namespace client
{

class Camera
{
public:
	Camera();
	~Camera();

	void Run();
	void SetCamera(float zoom, float xAngle, float yAngle);

	const float PI = 3.14159f;

private:
	float camXAngle = 0.0f;
	float camYAngle = 0.0f;
	float camZoom = 0.0f;
};

}
