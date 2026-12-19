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
#include "common/stream.h"
#include "image/bmp.h"

namespace MysticPalace {

ActionPackLevel::ActionPackLevel(const ActionPackResources &resources) : _resources(resources) {}

bool ActionPackLevel::load(const Common::String &fileName, ActionPackResources::DisplayMode mode) {
	_scene = nullptr;
	_sceneEvents.clear();
	_ended = false;
	_segment = nullptr;
	_surface = nullptr;
	_decoder.close();
	_sprites.clear();
	_objects.clear();
	for (Timer &timer : _timers)
		timer = Timer();
	_animationStarted = false;
	_shotType = nullptr;
	_mode = mode;
	if (!_resources.loadProject(fileName, _project) || !_resources.loadVideo(_project.video(), mode, _decoder))
		return false;

	_objects.resize(_project.objects().size());
	setShotType(_project.initialShotType());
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

	if (_scene != scene) {
		_sceneEvents.clear();
		for (const ActionPackProject::Event &event : _project.events()) {
			if (event.scene == scene->name)
				_sceneEvents.push_back(&event);
		}
		_scene = scene;
	}
	_segment = segment;
	++_sceneGeneration;
	debug(2, "Mystic Palace: scene %s frames %u-%u", name.c_str(), segment->firstFrame, segment->lastFrame);
	return true;
}

bool ActionPackLevel::isStableScene(const Common::String &name) const {
	const auto *scene = _project.findScene(name);
	if (!scene || scene->mode != 1)
		return false;
	const auto *segment = _project.findFilmSegment(scene->filmSegment);
	return segment && segment->firstFrame == segment->lastFrame;
}

bool ActionPackLevel::seek(uint32 frame) {
	const uint32 count = _decoder.getFrameCount();
	if (!count || frame > count)
		return false;

	// An end trigger can reference the frame immediately after the final
	// decodable frame. Preserve the last surface at that boundary.
	if (frame < count) {
		// AVI may encode a repeated image as an empty frame. After a seek,
		// find its preceding image instead of reusing the old scene's surface.
		uint32 first = frame;
		const Graphics::Surface *surface;
		for (;;) {
			if (!_decoder.seekToFrame(first))
				return false;
			surface = _decoder.decodeNextFrame();
			if (_decoder.getCurFrame() != int32(first))
				return false;
			if (surface)
				break;
			if (first == 0)
				return false;
			--first;
		}
		for (uint32 current = first + 1; current <= frame; ++current) {
			const Graphics::Surface *decoded = _decoder.decodeNextFrame();
			if (_decoder.getCurFrame() != int32(current))
				return false;
			if (decoded)
				surface = decoded;
		}
		_surface = surface;
	}
	_frame = frame;
	return true;
}

ActionPackLevel::Advance ActionPackLevel::advance() {
	if (!_segment)
		return kVideoError;
	const bool reverse = _segment->firstFrame > _segment->lastFrame;
	if (_scene->mode == 0 && (atVideoEnd() || (reverse && _frame == 0)))
		return kFinished;
	if (_scene->mode != 0 && ((reverse && _frame <= _segment->lastFrame) ||
	                         (!reverse && _frame >= _segment->lastFrame)))
		return kStationary;

	if (reverse)
		return seek(_frame - 1) ? kFrameReady : kVideoError;

	const uint32 next = _frame + 1;
	if (next == _decoder.getFrameCount()) {
		_frame = next;
		return kBoundary;
	}

	const Graphics::Surface *decoded = _decoder.decodeNextFrame();
	if (_decoder.getCurFrame() != int32(next))
		return kVideoError;
	if (decoded)
		_surface = decoded;

	_frame = next;
	return kFrameReady;
}

bool ActionPackLevel::resetTimer(uint32 id, uint32 now) {
	if (id >= ARRAYSIZE(_timers))
		return false;
	_timers[id].enabled = true;
	_timers[id].start = now;
	debug(3, "Mystic Palace: ActionPack timer %u reset", id);
	return true;
}

bool ActionPackLevel::timerReady(uint32 id, uint32 timeout, uint32 now) const {
	return id < ARRAYSIZE(_timers) && _timers[id].enabled && now - _timers[id].start >= timeout;
}

ActionPackLevel::EventResult ActionPackLevel::apply(const ActionPackProject::Event &event, uint32 now) {
	switch (event.action) {
	case 0:
		if (event.targetFrame != _frame && !seek(event.targetFrame))
			return kInvalidTarget;
		return kChanged;
	case 1: return enterScene(event.targetScene) ? kChanged : kInvalidTarget;
	case 2: return kEndLevel;
	case 3: return resetTimer(event.targetFrame, now) ? kTimerReset : kInvalidTarget;
	case 4: return kInvokeScript;
	case 5: return kPlaySound;
	default: return kUnsupportedAction;
	}
}

const ActionPackProject::Event *ActionPackLevel::eventAt(uint32 position) const {
	return position < _sceneEvents.size() ? _sceneEvents[position] : nullptr;
}

bool ActionPackLevel::playSound(Audio::Mixer &mixer, const Common::String &name, SoundPlayback kind) {
	return playSoundAt(mixer, name, kind, 0);
}

bool ActionPackLevel::playSoundAt(Audio::Mixer &mixer, const Common::String &name, SoundPlayback kind, uint32 offset) {
	for (const ActionPackProject::Sound &sound : _project.sounds()) {
		if (sound.name != name)
			continue;

		auto *stream = _resources.openSound(sound.fileName);
		if (!stream)
			return false;

		const bool loop = kind != kOneShotEffect && sound.loop;
		const uint32 length = stream->getLength().msecs();
		if (offset && (!length || (!loop && offset >= length))) {
			delete stream;
			return true;
		}
		if (offset && !stream->seek(Audio::Timestamp(0, offset % length, 1000))) {
			delete stream;
			return false;
		}
		SoundState &state = _sounds[name];
		mixer.stopHandle(state.handle);
		state.kind = kind;
		state.offset = offset;
		Audio::AudioStream *playback = stream;
		if (loop)
			playback = new Audio::LoopingAudioStream(stream, 0, DisposeAfterUse::YES, false);
		mixer.playStream(kind == kBackgroundMusic ? Audio::Mixer::kMusicSoundType : Audio::Mixer::kSFXSoundType, &state.handle, playback);
		return true;
	}
	// An unresolved background falls back to the default sound, which has no stream on the original CD.
	return kind == kBackgroundMusic;
}

bool ActionPackLevel::playBackground(Audio::Mixer &mixer) {
	const Common::String &name = _project.backgroundSound();
	return name.empty() || playSound(mixer, name, kBackgroundMusic);
}

void ActionPackLevel::stopSounds(Audio::Mixer &mixer) {
	for (const auto &sound : _sounds)
		mixer.stopHandle(sound._value.handle);
	_sounds.clear();
}

bool ActionPackLevel::saveState(Common::WriteStream &stream, Audio::Mixer &mixer, uint32 now) const {
	const auto writeName = [&stream](const Common::String &name) {
		stream.writeByte(name.size());
		stream.write(name.c_str(), name.size());
	};
	writeName(_scene->name);
	stream.writeUint32LE(_frame);
	writeName(_shotType ? _shotType->name : Common::String());
	stream.writeByte(_animationStarted);
	stream.writeUint32LE(now - _animationStart);
	for (const Timer &timer : _timers) {
		stream.writeByte(timer.enabled);
		stream.writeUint32LE(now - timer.start);
	}
	stream.writeUint32LE(_objects.size());
	for (const ObjectState &state : _objects) {
		stream.writeByte(state.enabled | (state.moved << 1));
		stream.writeSint32LE(state.x);
		stream.writeSint32LE(state.y);
	}
	Common::Array<SavedSound> sounds;
	for (const auto &sound : _sounds) {
		const SoundState &state = sound._value;
		if (mixer.isSoundHandleActive(state.handle))
			sounds.push_back({sound._key, state.kind, state.offset + mixer.getSoundElapsedTime(state.handle)});
	}
	stream.writeUint16LE(sounds.size());
	for (const SavedSound &sound : sounds) {
		writeName(sound.name);
		stream.writeByte(sound.kind);
		stream.writeUint32LE(sound.offset);
	}
	return !stream.err();
}

bool ActionPackLevel::loadState(Common::ReadStream &stream) {
	const auto readName = [&stream](Common::String &name) {
		char bytes[30];
		const uint8 length = stream.readByte();
		if (length > sizeof(bytes) || stream.read(bytes, length) != length || memchr(bytes, 0, length))
			return false;
		name = Common::String(bytes, length);
		return true;
	};
	Common::String scene, shotType;
	if (!readName(scene))
		return false;
	const uint32 frame = stream.readUint32LE();
	if (!readName(shotType) || (!shotType.empty() && !setShotType(shotType)) || !enterScene(scene) || !seek(frame))
		return false;
	if (shotType.empty())
		_shotType = nullptr;
	const uint8 animationStarted = stream.readByte();
	if (animationStarted > 1)
		return false;
	_animationStarted = animationStarted;
	_animationStart = stream.readUint32LE();
	for (Timer &timer : _timers) {
		const uint8 enabled = stream.readByte();
		if (enabled > 1)
			return false;
		timer.enabled = enabled;
		timer.start = stream.readUint32LE();
	}
	if (stream.readUint32LE() != _objects.size())
		return false;
	for (ObjectState &state : _objects) {
		const uint8 flags = stream.readByte();
		if (flags > 3)
			return false;
		state.enabled = flags & 1;
		state.moved = flags & 2;
		state.x = stream.readSint32LE();
		state.y = stream.readSint32LE();
	}
	const uint16 count = stream.readUint16LE();
	if (count > _project.sounds().size())
		return false;
	for (uint16 i = 0; i < count; ++i) {
		SavedSound sound;
		if (!readName(sound.name) || sound.name.empty())
			return false;
		const uint8 kind = stream.readByte();
		if (kind > kBackgroundMusic)
			return false;
		sound.kind = static_cast<SoundPlayback>(kind);
		sound.offset = stream.readUint32LE();
		bool found = false;
		for (const auto &entry : _project.sounds())
			found |= entry.name == sound.name;
		if (!found)
			return false;
		_savedSounds.push_back(sound);
	}
	return !stream.err() && !stream.eos();
}

bool ActionPackLevel::resumeState(Audio::Mixer &mixer, uint32 now) {
	_animationStart = now - _animationStart;
	for (Timer &timer : _timers)
		timer.start = now - timer.start;
	for (const SavedSound &sound : _savedSounds) {
		if (!playSoundAt(mixer, sound.name, sound.kind, sound.offset))
			return false;
	}
	_savedSounds.clear();
	return true;
}

int ActionPackLevel::findActiveObject(const Common::String &name) const {
	if (!_scene)
		return -1;
	for (uint32 i = 0; i < _project.objects().size(); ++i) {
		const auto &object = _project.objects()[i];
		if (object.name == name && object.enemySet == _scene->enemySet)
			return i;
	}
	return -1;
}

bool ActionPackLevel::setObjectPosition(const Common::String &name, int32 x, int32 y) {
	const int index = findActiveObject(name);
	if (index < 0)
		return false;
	ObjectState &state = _objects[index];
	state.moved = true;
	state.x = x;
	state.y = y;
	return true;
}

bool ActionPackLevel::enableObject(const Common::String &name, int32 state) {
	const int index = findActiveObject(name);
	if (index < 0)
		return false;
	_objects[index].enabled = state != 0;
	return true;
}

bool ActionPackLevel::setShotType(const Common::String &name) {
	const auto *shot = _project.findShotType(name);
	if (!shot)
		return false;
	_shotType = shot;
	return true;
}

const Graphics::ManagedSurface *ActionPackLevel::image(const ActionPackProject::ImageGroup &group,
		const Graphics::PixelFormat &format, uint32 elapsed) {
	if (group.frames.empty())
		return nullptr;

	uint32 index = 0;
	if ((group.flags & 3) == 3 && group.interval)
		index = (elapsed / group.interval) % group.frames.size();

	const auto &name = group.frames[index];
	auto found = _sprites.find(name);
	if (found != _sprites.end() && found->_value->format == format)
		return found->_value.get();

	Image::BitmapDecoder decoder;
	if (!_resources.loadBitmap(name, _mode, decoder) || !decoder.getSurface()) {
		warning("Mystic Palace: could not read sprite %s", name.c_str());
		return nullptr;
	}
	Common::SharedPtr<Graphics::ManagedSurface> sprite(new Graphics::ManagedSurface());
	sprite->copyFrom(*decoder.getSurface());
	if (sprite->format != format)
		sprite->convertToInPlace(format, decoder.getPalette().data(), 256);
	_sprites[name] = sprite;
	return sprite.get();
}

void ActionPackLevel::drawSprite(Graphics::ManagedSurface &target, const Graphics::ManagedSurface &sprite,
		const ActionPackProject::ImageGroup &group, const Common::Rect &rect) {
	const uint32 key = sprite.format.RGBToColor(group.key[0], group.key[1], group.key[2]);
	target.transBlitFrom(static_cast<const Graphics::Surface &>(sprite),
		Common::Rect(sprite.w, sprite.h), rect, key);
}

void ActionPackLevel::drawOverlays(Graphics::ManagedSurface &area, Common::Point pointer, uint32 now) {
	if (!usesVideoCoordinates())
		return;
	if (!_animationStarted) {
		_animationStart = now;
		_animationStarted = true;
	}
	const uint32 elapsed = now - _animationStart;
	const int scale = _mode == ActionPackResources::kTrueColor ? 2 : 1;
	bool overObject = false;
	for (uint32 i = 0; i < _project.objects().size(); ++i) {
		const auto &object = _project.objects()[i];
		const ObjectState &state = _objects[i];
		const uint32 index = _frame - object.first;
		if (!state.enabled || object.enemySet != _scene->enemySet || index >= object.frames.size())
			continue;

		const auto &frame = object.frames[index];
		if (!frame.visible || frame.group >= object.groups.size())
			continue;
		const int64 deltaX = state.moved ? int64(state.x) - int64(frame.anchorX) * scale : 0;
		const int64 deltaY = state.moved ? int64(state.y) - int64(frame.anchorY) * scale : 0;
		const int64 left = int64(frame.rect[0]) * scale + deltaX;
		const int64 top = int64(frame.rect[1]) * scale + deltaY;
		const int64 right = int64(frame.rect[2]) * scale + deltaX;
		const int64 bottom = int64(frame.rect[3]) * scale + deltaY;
		if (left < -32768 || top < -32768 || right > 32767 || bottom > 32767 ||
		    left >= right || top >= bottom || right <= 0 || bottom <= 0 || left >= area.w || top >= area.h)
			continue;

		const Common::Rect rect(left, top, right, bottom);
		overObject |= rect.contains(pointer);
		const auto *group = _project.findImageGroup(object.groups[frame.group]);
		if (group) {
			if (const auto *sprite = image(*group, area.format, elapsed))
				drawSprite(area, *sprite, *group, rect);
		}
	}

	if (!_shotType || !Common::Rect(area.w, area.h).contains(pointer))
		return;

	const Common::String &name = _shotType->useHover && overObject ? _shotType->hoverCursor : _shotType->cursor;
	const auto *group = _project.findImageGroup(name);
	if (group) {
		if (const auto *sprite = image(*group, area.format, elapsed)) {
			const int x = CLIP<int>(pointer.x - sprite->w / 2, 0, MAX(0, area.w - sprite->w));
			const int y = CLIP<int>(pointer.y - sprite->h / 2, 0, MAX(0, area.h - sprite->h));
			drawSprite(area, *sprite, *group, Common::Rect(x, y, x + sprite->w, y + sprite->h));
		}
	}
}

} // End of namespace MysticPalace
