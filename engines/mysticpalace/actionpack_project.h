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

#ifndef MYSTICPALACE_ACTIONPACK_PROJECT_H
#define MYSTICPALACE_ACTIONPACK_PROJECT_H

#include "common/array.h"
#include "common/str.h"

namespace Common {
class SeekableReadStream;
}

namespace MysticPalace {

class ActionPackProject {
public:
	struct ImageGroup {
		Common::String name;
		Common::Array<Common::String> frames;
		byte key[3];
		uint32 flags;
		uint32 interval;
	};

	struct ShotType {
		Common::String name;
		Common::String cursor;
		Common::String hoverCursor;
		bool useHover;
	};

	struct ObjectFrame {
		int32 anchorX;
		int32 anchorY;
		int32 rect[4];
		uint32 group;
		bool visible;
	};

	struct Object {
		Common::String name;
		Common::String enemySet;
		Common::Array<Common::String> groups;
		Common::Array<ObjectFrame> frames;
		uint32 first;
	};

	struct Sound {
		Common::String name;
		Common::String fileName;
		bool loop;
	};

	struct FilmSegment {
		Common::String name;
		uint32 firstFrame;
		uint32 lastFrame;
	};

	struct Event {
		enum Trigger {
			kClick = 0,
			kExactFrame = 1,
			kTimer = 2,
			kHover = 3
		};

		enum Match {
			kNoMatch,
			kMatched,
			kNeedsTimer,
			kUnknownTrigger
		};

		Match matches(uint32 frame, bool frameAdvanced, bool leftPress, int32 x, int32 y, bool doubleCoordinates) const;
		Common::String name;
		Common::String scene;
		Common::String callback;
		Common::String targetScene;
		Common::String targetSound;
		uint32 trigger;
		uint32 firstFrame;
		uint32 lastFrame;
		int32 region[4];
		uint32 action;
		uint32 targetFrame;
	};

	struct Scene {
		Common::String name;
		Common::String filmSegment;
		Common::String enemySet;
		uint32 mode;
	};

	bool load(Common::SeekableReadStream &stream);

	const Common::String &initialScene() const { return _initialScene; }
	const Common::String &initialShotType() const { return _initialShotType; }
	const Common::Array<Object> &objects() const { return _objects; }
	const ImageGroup *findImageGroup(const Common::String &name) const;
	const ShotType *findShotType(const Common::String &name) const;
	const Common::String &video() const { return _video; }
	const Common::String &backgroundSound() const { return _backgroundSound; }
	const Common::Array<ImageGroup> &images() const { return _images; }
	const Common::Array<Sound> &sounds() const { return _sounds; }
	const Common::Array<FilmSegment> &filmSegments() const { return _filmSegments; }
	const Common::Array<Event> &events() const { return _events; }
	const Common::Array<Scene> &scenes() const { return _scenes; }

	const Scene *findScene(const Common::String &name) const;
	const FilmSegment *findFilmSegment(const Common::String &name) const;

private:
	Common::String _video;
	Common::String _initialScene;
	Common::String _initialShotType;
	Common::Array<ShotType> _shotTypes;
	Common::Array<Object> _objects;
	Common::String _backgroundSound;
	Common::Array<ImageGroup> _images;
	Common::Array<Sound> _sounds;
	Common::Array<FilmSegment> _filmSegments;
	Common::Array<Event> _events;
	Common::Array<Scene> _scenes;
};

} // End of namespace MysticPalace

#endif