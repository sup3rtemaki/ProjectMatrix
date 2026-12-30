#include "world/captureFlag.h"

#include "drawing_functions.h"

#include <algorithm>
#include <cmath>
#include <iostream>

CaptureFlag::CaptureFlag(SDL_Renderer* renderer, const std::string& texturePath) {
	texture_ = loadTexture(texturePath, renderer);
	if (texture_ == nullptr) std::cerr << "[CaptureFlag] Cannot load " << texturePath << std::endl;
	x = y = 0.0f;
	solid = false;
	collideWithSolids = false;
}

CaptureFlag::~CaptureFlag() {
	if (texture_ != nullptr) SDL_DestroyTexture(texture_);
}

void CaptureFlag::tick(float elapsedSeconds) {
	animationSeconds_ = std::fmod(animationSeconds_ + std::max(0.0f, elapsedSeconds), 2.0f);
}

void CaptureFlag::draw(const RenderContext& context) {
	drawAt(context, x, y);
}

void CaptureFlag::drawAt(const RenderContext& context, float drawX, float drawY) {
	if (texture_ == nullptr || !active) return;
	const int frame = static_cast<int>(animationSeconds_ / 0.1f) % 20;
	const SDL_Rect source{ (frame % 5) * 64, (frame / 5) * 64, 64, 64 };
	const SDL_Rect dest{ static_cast<int>(drawX) - context.camera.x - 32,
		static_cast<int>(drawY) - context.camera.y - 32, 64, 64 };
	SDL_RenderCopy(context.renderer, texture_, &source, &dest);
}
