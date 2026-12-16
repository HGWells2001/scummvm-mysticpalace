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
	};

	struct Sound {
		Common::String name;
		Common::String fileName;
	};

	struct FilmSegment {
		Common::String name;
		uint32 firstFrame;
		uint32 lastFrame;
	};

	struct Event {
		Common::String name;
		Common::String scene;
		uint32 firstFrame;
		uint32 lastFrame;
		int32 region[4];
		uint32 action;
	};

	struct Scene {
		Common::String name;
		Common::String filmSegment;
		Common::String enemySet;
	};

	bool load(Common::SeekableReadStream &stream);

	const Common::String &video() const { return _video; }
	const Common::String &backgroundSound() const { return _backgroundSound; }
	const Common::Array<ImageGroup> &images() const { return _images; }
	const Common::Array<Sound> &sounds() const { return _sounds; }
	const Common::Array<FilmSegment> &filmSegments() const { return _filmSegments; }
	const Common::Array<Event> &events() const { return _events; }
	const Common::Array<Scene> &scenes() const { return _scenes; }

private:
	Common::String _video;
	Common::String _backgroundSound;
	Common::Array<ImageGroup> _images;
	Common::Array<Sound> _sounds;
	Common::Array<FilmSegment> _filmSegments;
	Common::Array<Event> _events;
	Common::Array<Scene> _scenes;
};

} // End of namespace MysticPalace

#endif