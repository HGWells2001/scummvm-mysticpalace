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

#include "mysticpalace/actionpack_level.h"

#include "audio/audiostream.h"
#include "common/debug.h"

namespace MysticPalace {

ActionPackLevel::ActionPackLevel(const ActionPackResources &resources) : _resources(resources) {}

bool ActionPackLevel::load(const Common::String &fileName, ActionPackResources::DisplayMode mode) {
	_scene = nullptr;
	_ended = false;
	_segment = nullptr;
	_surface = nullptr;
	_decoder.close();
	if (!_resources.loadProject(fileName, _project) || !_resources.loadVideo(_project.video(), mode, _decoder))
		return false;

	return enterScene(_project.initialScene());
}

bool ActionPackLevel::enterScene(const Common::String &name) {
	const ActionPackProject::Scene *scene = _project.findScene(name);
	if (!scene)
		return false;

	const ActionPackProject::FilmSegment *segment = _project.findFilmSegment(scene->filmSegment);
	if (!segment || segment->firstFrame >= _decoder.getFrameCount() ||
	    segment->lastFrame > _decoder.getFrameCount() || !seek(segment->firstFrame))
		return false;

	_scene = scene;
	_segment = segment;
	++_sceneGeneration;
	debug(2, "Mystic Palace: scene %s frames %u-%u", name.c_str(), segment->firstFrame, segment->lastFrame);
	return true;
}

bool ActionPackLevel::seek(uint32 frame) {
	const uint32 count = _decoder.getFrameCount();
	if (!count || frame > count)
		return false;

	// An end trigger can reference the frame immediately after the final
	// decodable frame. Preserve the last surface at that boundary.
	if (frame < count) {
		if (!_decoder.seekToFrame(frame))
			return false;
		_surface = _decoder.decodeNextFrame();
		if (!_surface)
			return false;
	}
	_frame = frame;
	return true;
}

ActionPackLevel::Advance ActionPackLevel::advance() {
	if (!_segment)
		return kVideoError;
	const bool reverse = _segment->firstFrame > _segment->lastFrame;
	if ((reverse && _frame <= _segment->lastFrame) || (!reverse && _frame >= _segment->lastFrame))
		return kStationary;

	if (reverse)
		return seek(_frame - 1) ? kFrameReady : kVideoError;

	const uint32 next = _frame + 1;
	if (next == _decoder.getFrameCount()) {
		_frame = next;
		return kBoundary;
	}

	_surface = _decoder.decodeNextFrame();
	if (!_surface)
		return kVideoError;

	_frame = next;
	return kFrameReady;
}

ActionPackLevel::EventResult ActionPackLevel::apply(const ActionPackProject::Event &event) {
	switch (event.action) {
	case 0: return seek(event.targetFrame) ? kChanged : kInvalidTarget;
	case 1: return enterScene(event.targetScene) ? kChanged : kInvalidTarget;
	case 2: return kEndLevel;
	case 4: return kInvokeScript;
	default: return kUnsupportedAction;
	}
}

const ActionPackProject::Event *ActionPackLevel::eventAt(uint32 position) const {
	if (!_scene)
		return nullptr;

	for (const ActionPackProject::Event &event : _project.events()) {
		if (event.scene == _scene->name && position-- == 0)
			return &event;
	}
	return nullptr;
}

bool ActionPackLevel::playSound(Audio::Mixer &mixer, const Common::String &name, bool background) {
	for (const ActionPackProject::Sound &sound : _project.sounds()) {
		if (sound.name != name)
			continue;

		auto *stream = _resources.openSound(sound.fileName);
		if (!stream)
			return false;

		Audio::SoundHandle &handle = _sounds[name];
		mixer.stopHandle(handle);
		Audio::AudioStream *playback = background && sound.loop ? Audio::makeLoopingAudioStream(stream, 0) : stream;
		mixer.playStream(background ? Audio::Mixer::kMusicSoundType : Audio::Mixer::kSFXSoundType, &handle, playback);
		return true;
	}
	return false;
}

bool ActionPackLevel::playBackground(Audio::Mixer &mixer) {
	const Common::String &name = _project.backgroundSound();
	return name.empty() || playSound(mixer, name, true);
}

void ActionPackLevel::stopSounds(Audio::Mixer &mixer) {
	for (const auto &sound : _sounds)
		mixer.stopHandle(sound._value);
	_sounds.clear();
}

} // End of namespace MysticPalace
