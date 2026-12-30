#pragma once

#include "entity.h"

class CaptureFlag : public Entity {
public:
	CaptureFlag(SDL_Renderer* renderer, const std::string& texturePath);
	~CaptureFlag() override;

	bool valid() const { return texture_ != nullptr; }
	void tick(float elapsedSeconds);
	void draw(const RenderContext& context) override;
	void drawAt(const RenderContext& context, float drawX, float drawY);
	void changeAnimation(int, bool, string = "") override {}

private:
	SDL_Texture* texture_ = nullptr;
	float animationSeconds_ = 0.0f;
};
