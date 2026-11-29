/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::ReactionFlyRust {

struct Parabola {
	double a;
	double b;
};

struct FlightPhase {
	double sourceOpacity;
	bool paintSource;
	bool paintCenter;
};

struct MiniCopy {
	double maxScale;
	double duration;
	int flyUp;
	int finalX;
	int finalY;
};

struct MiniPhase {
	double progress;
	double scale;
	bool visible;
};

extern "C" {

using RandomIndex = int (*)(int count);

Parabola tdesktop_reaction_fly_parabola(int from, int to, int top);
double tdesktop_reaction_fly_parabola_value(
	Parabola parabola,
	int from,
	double progress);
std::int64_t tdesktop_reaction_fly_duration();
std::int64_t tdesktop_reaction_fly_mini_duration();
FlightPhase tdesktop_reaction_fly_phase(double progress);
double tdesktop_reaction_fly_effect_scale_progress(
	int left,
	double rate,
	std::int64_t scaleOutDuration);
double tdesktop_reaction_fly_scale(double progress, double target);
std::size_t tdesktop_reaction_fly_mini_count();
MiniCopy tdesktop_reaction_fly_generate_mini(
	int size,
	int customSize,
	double multiplier,
	RandomIndex randomIndex);
MiniPhase tdesktop_reaction_fly_mini_phase(
	double progress,
	double duration,
	double maxScale);

} // extern "C"

} // namespace Ui::ReactionFlyRust
