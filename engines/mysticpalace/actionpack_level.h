/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.

 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.

 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef MYSTICPALACE_ACTIONPACK_LEVEL_H
#define MYSTICPALACE_ACTIONPACK_LEVEL_H

#include "mysticpalace/actionpack_project.h"
#include "mysticpalace/actionpack_resources.h"
#include "video/avi_decoder.h"

namespace MysticPalace {

class ActionPackLevel {
public:
	enum Advance { kFrameReady, kBoundary, kStationary, kVideoError };
	enum EventResult { kChanged, kEndLevel, kInvokeScript, kUnsupportedAction, kInvalidTarget };

	// ActionPack action 2 ends PlayAPLevel with this return value.
	enum { kCompletedLevel = 3 };

	explicit ActionPackLevel(const ActionPackResources &resources);

	bool load(const Common::String &fileName, ActionPackResources::DisplayMode mode);
	bool enterScene(const Common::String &name);
	bool seek(uint32 frame);
	Advance advance();
	EventResult apply(const ActionPackProject::Event &event);

	uint32 frame() const { return _frame; }
	const Graphics::Surface *surface() const { return _surface; }
	const ActionPackProject::Event *eventAt(uint32 position) const;
	const ActionPackProject::Sound *backgroundSound() const;

private:
	const ActionPackResources &_resources;
	ActionPackProject _project;
	Video::AVIDecoder _decoder;
	const ActionPackProject::Scene *_scene = nullptr;
	const ActionPackProject::FilmSegment *_segment = nullptr;
	const Graphics::Surface *_surface = nullptr;
	uint32 _frame = 0;
};

} // End of namespace MysticPalace

#endif