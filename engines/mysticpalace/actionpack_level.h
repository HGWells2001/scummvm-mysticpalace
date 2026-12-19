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

#include "audio/mixer.h"
#include "common/hashmap.h"
#include "common/ptr.h"
#include "graphics/managed_surface.h"
#include "mysticpalace/actionpack_project.h"
#include "mysticpalace/actionpack_resources.h"
#include "video/avi_decoder.h"

namespace Common {
class ReadStream;
class WriteStream;
}

namespace MysticPalace {

class ActionPackLevel {
public:
	enum Advance { kFrameReady, kBoundary, kFinished, kStationary, kVideoError };
	enum EventResult { kChanged, kTimerReset, kEndLevel, kInvokeScript, kPlaySound, kUnsupportedAction, kInvalidTarget };

	// ActionPack action 2 ends PlayAPLevel with this return value.
	enum { kCompletedLevel = 3 };

	explicit ActionPackLevel(const ActionPackResources &resources);

	bool load(const Common::String &fileName, ActionPackResources::DisplayMode mode);
	bool enterScene(const Common::String &name);
	bool seek(uint32 frame);
	Advance advance();
	EventResult apply(const ActionPackProject::Event &event, uint32 now);
	bool resetTimer(uint32 id, uint32 now);
	bool timerReady(uint32 id, uint32 timeout, uint32 now) const;

	void end(int32 result) { _ended = true; _result = result; }
	bool ended() const { return _ended; }
	int32 result() const { return _result; }
	uint32 sceneGeneration() const { return _sceneGeneration; }
	const Common::String &sceneName() const { return _scene->name; }
	bool isStableScene(const Common::String &name) const;
	bool usesVideoCoordinates() const { return _scene && _scene->mode == 1; }
	bool atVideoEnd() const { return _scene && _scene->mode == 0 && _frame == _decoder.getFrameCount(); }
	uint32 frame() const { return _frame; }
	const Graphics::Surface *surface() const { return _surface; }
	const byte *palette() { return _decoder.getPalette(); }
	const ActionPackProject::Event *eventAt(uint32 position) const;
	enum SoundPlayback { kOneShotEffect, kEventEffect, kBackgroundMusic };
	bool playSound(Audio::Mixer &mixer, const Common::String &name, SoundPlayback kind = kOneShotEffect);
	bool playBackground(Audio::Mixer &mixer);
	void stopSounds(Audio::Mixer &mixer);
	bool setObjectPosition(const Common::String &name, int32 x, int32 y);
	bool enableObject(const Common::String &name, int32 state);
	bool setShotType(const Common::String &name);
	void drawOverlays(Graphics::ManagedSurface &area, Common::Point pointer, uint32 now);
	bool saveState(Common::WriteStream &stream, Audio::Mixer &mixer, uint32 now) const;
	bool loadState(Common::ReadStream &stream);
	bool resumeState(Audio::Mixer &mixer, uint32 now);

private:
	struct Timer {
		bool enabled = false;
		uint32 start = 0;
	} _timers[10];

	struct ObjectState {
		bool enabled = true;
		bool moved = false;
		int32 x = 0;
		int32 y = 0;
	};
	struct SoundState {
		Audio::SoundHandle handle;
		SoundPlayback kind = kOneShotEffect;
		uint32 offset = 0;
	};
	struct SavedSound {
		Common::String name;
		SoundPlayback kind;
		uint32 offset;
	};
	bool playSoundAt(Audio::Mixer &mixer, const Common::String &name, SoundPlayback kind, uint32 offset);

	int findActiveObject(const Common::String &name) const;
	const Graphics::ManagedSurface *image(const ActionPackProject::ImageGroup &group,
		const Graphics::PixelFormat &format, uint32 now);
	void drawSprite(Graphics::ManagedSurface &target, const Graphics::ManagedSurface &sprite,
		const ActionPackProject::ImageGroup &group, const Common::Rect &rect);

	const ActionPackResources &_resources;
	ActionPackProject _project;
	Video::AVIDecoder _decoder;
	Common::Array<ObjectState> _objects;
	Common::HashMap<Common::String, Common::SharedPtr<Graphics::ManagedSurface>> _sprites;
	const ActionPackProject::ShotType *_shotType = nullptr;
	uint32 _animationStart = 0;
	bool _animationStarted = false;
	ActionPackResources::DisplayMode _mode = ActionPackResources::kTrueColor;
	Common::HashMap<Common::String, SoundState> _sounds;
	Common::Array<SavedSound> _savedSounds;
	const ActionPackProject::Scene *_scene = nullptr;
	Common::Array<const ActionPackProject::Event *> _sceneEvents;
	const ActionPackProject::FilmSegment *_segment = nullptr;
	const Graphics::Surface *_surface = nullptr;
	uint32 _frame = 0;
	uint32 _sceneGeneration = 0;
	bool _ended = false;
	int32 _result = 0;
};

} // End of namespace MysticPalace

#endif
