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

#include "mysticpalace/actionpack_project.h"

#include "common/endian.h"
#include "common/stream.h"

namespace MysticPalace {
namespace {

class ProjectReader {
public:
	explicit ProjectReader(Common::SeekableReadStream &stream) : _stream(stream) {}

	bool seek(uint32 position) {
		return position <= _stream.size() && _stream.seek(position);
	}

	bool read(byte *destination, uint32 size) {
		return size <= remaining() && _stream.read(destination, size) == size;
	}

	bool readU32(uint32 &value) {
		byte field[4];
		if (!read(field, sizeof(field)))
			return false;
		value = READ_LE_UINT32(field);
		return true;
	}

	bool readCount(uint32 &count, uint32 minRecordSize) {
		return readU32(count) && count <= remaining() / minRecordSize;
	}

	bool readRecord(byte *destination, uint32 size) {
		return read(destination, size) && READ_LE_UINT32(destination) == size;
	}

	bool skip(uint64 size) {
		return size <= remaining() && _stream.seek(size, SEEK_CUR);
	}

	bool skipRecords(uint32 recordSize) {
		uint32 count;
		if (!readCount(count, recordSize))
			return false;
		for (uint32 i = 0; i < count; ++i) {
			uint32 size;
			if (!readU32(size) || size != recordSize || !skip(size - 4))
				return false;
		}
		return true;
	}

	uint64 remaining() const {
		const int64 size = _stream.size();
		const int64 position = _stream.pos();
		return position >= 0 && size >= position ? size - position : 0;
	}

private:
	Common::SeekableReadStream &_stream;
};

bool readName(const byte *field, uint32 size, Common::String &value) {
	const char *start = reinterpret_cast<const char *>(field);
	const char *end = static_cast<const char *>(memchr(start, 0, size));
	if (!end)
		return false;
	value = Common::String(start, end);
	return true;
}

// The original tooling wrote absolute Windows paths. Resolve assets by the
// last component inside their dedicated resource directory.
bool readFileName(const byte *field, uint32 size, Common::String &value) {
	Common::String path;
	if (!readName(field, size, path))
		return false;

	uint32 start = 0;
	for (uint32 i = 0; i < path.size(); ++i) {
		if (path[i] == '\\' || path[i] == '/')
			start = i + 1;
	}

	value = path.substr(start);
	return value != "." && value != ".." && !value.contains(':');
}

} // End of anonymous namespace

bool ActionPackProject::load(Common::SeekableReadStream &stream) {
	static const char signature[] = "ActionPack - Editor Projektfile\r\nV2.50\r\n";
	static const uint32 pathWidth = 0x104;
	static const uint32 nameWidth = 30;
	static const uint32 tailSize = 0x5ad4;

	ProjectReader reader(stream);
	ActionPackProject project;
	byte header[sizeof(signature) - 1];
	byte path[pathWidth];
	byte initialScene[nameWidth];
	if (!reader.seek(0) || !reader.read(header, sizeof(header)) ||
	    memcmp(header, signature, sizeof(header)) || !reader.seek(0x1f2) ||
	    !reader.read(initialScene, nameWidth) || !readName(initialScene, nameWidth, project._initialScene) ||
	    !reader.seek(0x210) || !reader.read(initialScene, nameWidth) ||
	    !readName(initialScene, nameWidth, project._initialShotType) ||
	    !reader.seek(0x41c) ||
	    !reader.read(path, sizeof(path)) || !readFileName(path, sizeof(path), project._video) ||
	    !reader.seek(0xbd8))
		return false;

	byte image[0xfc];
	uint32 count;
	if (!reader.readCount(count, sizeof(image)))
		return false;
	project._images.resize(count);
	for (ImageGroup &group : project._images) {
		if (!reader.readRecord(image, sizeof(image)) || !readName(image + 4, nameWidth, group.name))
			return false;
		memcpy(group.key, image + 0x23, sizeof(group.key));
		group.flags = READ_LE_UINT32(image + 0x28);
		group.interval = READ_LE_UINT32(image + 0x30);
		const uint32 frames = READ_LE_UINT32(image + 0x2c);
		if (frames > reader.remaining() / pathWidth)
			return false;
		group.frames.resize(frames);
		for (Common::String &frame : group.frames) {
			if (!reader.read(path, pathWidth) || !readFileName(path, pathWidth, frame))
				return false;
		}
	}

	byte sound[0x1f8];
	if (!reader.readCount(count, sizeof(sound)))
		return false;
	project._sounds.resize(count);
	for (Sound &item : project._sounds) {
		if (!reader.readRecord(sound, sizeof(sound)) ||
		    !readName(sound + 8, nameWidth, item.name) ||
		    !readFileName(sound + 0x26, pathWidth, item.fileName))
			return false;
		item.loop = (READ_LE_UINT32(sound + 4) & 1) != 0;
	}

	byte shotType[0x1e8];
	if (!reader.readCount(count, sizeof(shotType)))
		return false;
	project._shotTypes.resize(count);
	for (ShotType &shot : project._shotTypes) {
		if (!reader.readRecord(shotType, sizeof(shotType)) ||
		    !readName(shotType + 4, nameWidth, shot.name) ||
		    !readName(shotType + 0x48, nameWidth, shot.cursor) ||
		    !readName(shotType + 0x11e, nameWidth, shot.hoverCursor))
			return false;
		shot.useHover = (READ_LE_UINT32(shotType + 0x13c) & 1) != 0;
	}
	if (!reader.skipRecords(0x1e4))
		return false;

	byte film[0xf8];
	if (!reader.readCount(count, sizeof(film)))
		return false;
	project._filmSegments.resize(count);
	for (FilmSegment &segment : project._filmSegments) {
		if (!reader.readRecord(film, sizeof(film)) || !readName(film + 4, nameWidth, segment.name))
			return false;
		segment.firstFrame = READ_LE_UINT32(film + 0x24);
		segment.lastFrame = READ_LE_UINT32(film + 0x28);
	}

	byte object[0x138];
	byte transform[0x2c];
	if (!reader.skipRecords(0x10c) || !reader.readCount(count, sizeof(object) + sizeof(transform)))
		return false;
	project._objects.resize(count);
	for (Object &item : project._objects) {
		if (!reader.read(object, sizeof(object)) ||
		    !readName(object + 4, nameWidth, item.name) ||
		    !readName(object + 0x40, nameWidth, item.enemySet))
			return false;
		item.first = READ_LE_UINT32(object + 0x60);
		const uint32 last = READ_LE_UINT32(object + 0x64);
		const uint32 groups = READ_LE_UINT32(object + 0x68);
		const uint64 frames = uint64(last) - item.first + 1;
		if (last < item.first || frames * sizeof(transform) + uint64(groups) * nameWidth > reader.remaining())
			return false;

		item.frames.resize(frames);
		for (ObjectFrame &frame : item.frames) {
			if (!reader.read(transform, sizeof(transform)))
				return false;
			frame.anchorX = static_cast<int32>(READ_LE_UINT32(transform + 4));
			frame.anchorY = static_cast<int32>(READ_LE_UINT32(transform + 8));
			for (uint32 i = 0; i < 4; ++i)
				frame.rect[i] = static_cast<int32>(READ_LE_UINT32(transform + 0xc + 4 * i));
			frame.group = READ_LE_UINT32(transform + 0x1c);
			frame.visible = READ_LE_UINT32(transform + 0x24) != 0;
		}
		item.groups.resize(groups);
		byte name[nameWidth];
		for (Common::String &group : item.groups) {
			if (!reader.read(name, nameWidth) || !readName(name, nameWidth, group))
				return false;
		}
	}

	byte event[0x258];
	if (!reader.readCount(count, sizeof(event)))
		return false;
	project._events.resize(count);
	for (Event &item : project._events) {
		if (!reader.readRecord(event, sizeof(event)) || !readName(event + 4, nameWidth, item.name) ||
		    !readName(event + 0x22, nameWidth, item.scene))
			return false;
		item.firstFrame = READ_LE_UINT32(event + 0x44);
		item.lastFrame = READ_LE_UINT32(event + 0x48);
		for (uint32 i = 0; i < 4; ++i)
			item.region[i] = static_cast<int32>(READ_LE_UINT32(event + 0x50 + 4 * i));
		item.trigger = READ_LE_UINT32(event + 0x40);
		item.action = READ_LE_UINT32(event + 0x60);
		item.targetFrame = READ_LE_UINT32(event + 0x64);
		if (item.action == 1 && !readName(event + 0x6c, nameWidth, item.targetScene))
			return false;
		if (item.action == 4 && !readName(event + 0x8a, nameWidth, item.callback))
			return false;
		if (item.action == 5 && !readName(event + 0x6c, nameWidth, item.targetSound))
			return false;
	}

	if (!reader.readCount(count, 0x26))
		return false;
	for (uint32 i = 0; i < count; ++i) {
		uint32 bodySize;
		if (!reader.skip(0x22) || !reader.readU32(bodySize) || bodySize < 4 || !reader.skip(bodySize - 4))
			return false;
	}

	byte scene[0x188];
	if (!reader.readCount(count, sizeof(scene)))
		return false;
	project._scenes.resize(count);
	for (Scene &item : project._scenes) {
		if (!reader.readRecord(scene, sizeof(scene)) || !readName(scene + 4, nameWidth, item.name) ||
		    !readName(scene + 0x22, nameWidth, item.filmSegment) ||
		    !readName(scene + 0x40, nameWidth, item.enemySet))
			return false;
		item.mode = READ_LE_UINT32(scene + 0x7c);
	}

	byte background[8 + nameWidth];
	if (reader.remaining() != tailSize || !reader.read(background, sizeof(background)) ||
	    !readName(background + 8, nameWidth, project._backgroundSound) || stream.err())
		return false;

	_initialScene = project._initialScene;
	_initialShotType = project._initialShotType;
	_shotTypes.swap(project._shotTypes);
	_objects.swap(project._objects);
	_video = project._video;
	_backgroundSound = project._backgroundSound;
	_images.swap(project._images);
	_sounds.swap(project._sounds);
	_filmSegments.swap(project._filmSegments);
	_events.swap(project._events);
	_scenes.swap(project._scenes);
	return true;
}

ActionPackProject::Event::Match ActionPackProject::Event::matches(uint32 frame, bool frameAdvanced,
		bool leftPress, int32 x, int32 y, bool doubleCoordinates) const {
	if (trigger == kExactFrame)
		return frameAdvanced && frame == lastFrame ? kMatched : kNoMatch;
	if (trigger == kTimer)
		return frameAdvanced ? kNeedsTimer : kNoMatch;
	if (frame < firstFrame || frame > lastFrame)
		return kNoMatch;
	if (trigger != kClick && trigger != kHover)
		return kUnknownTrigger;
	if (trigger == kClick && !leftPress)
		return kNoMatch;

	// ActionPack doubles the edges in the high-resolution display modes.
	// Keep the comparison in screen coordinates, even for centered AVI.
	const int64 scale = doubleCoordinates ? 2 : 1;
	const bool inside = x >= region[0] * scale && y >= region[1] * scale &&
	                    x <= region[2] * scale && y <= region[3] * scale;
	return inside ? kMatched : kNoMatch;
}

const ActionPackProject::Scene *ActionPackProject::findScene(const Common::String &name) const {
	for (const Scene &scene : _scenes) {
		if (scene.name == name)
			return &scene;
	}
	return nullptr;
}

const ActionPackProject::FilmSegment *ActionPackProject::findFilmSegment(const Common::String &name) const {
	for (const FilmSegment &segment : _filmSegments) {
		if (segment.name == name)
			return &segment;
	}
	return nullptr;
}

const ActionPackProject::ImageGroup *ActionPackProject::findImageGroup(const Common::String &name) const {
	for (const ImageGroup &group : _images) {
		if (group.name == name)
			return &group;
	}
	return nullptr;
}

const ActionPackProject::ShotType *ActionPackProject::findShotType(const Common::String &name) const {
	for (const ShotType &shot : _shotTypes) {
		if (shot.name == name)
			return &shot;
	}
	return nullptr;
}

} // End of namespace MysticPalace