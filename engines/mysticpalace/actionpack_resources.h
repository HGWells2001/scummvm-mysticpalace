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

#ifndef MYSTICPALACE_ACTIONPACK_RESOURCES_H
#define MYSTICPALACE_ACTIONPACK_RESOURCES_H

#include "common/fs.h"

namespace Audio {
class SeekableAudioStream;
}
namespace Image {
class BitmapDecoder;
}
namespace Video {
class AVIDecoder;
}

namespace MysticPalace {

class ActionPackProgram;
class ActionPackProject;

class ActionPackResources {
public:
	enum DisplayMode {
		kIndexed,
		kTrueColor
	};

	explicit ActionPackResources(const Common::FSNode &root);

	bool loadProgram(ActionPackProgram &program) const;
	bool loadProject(const Common::String &fileName, ActionPackProject &project) const;
	bool loadBitmap(const Common::String &fileName, DisplayMode mode, Image::BitmapDecoder &decoder) const;
	bool loadVideo(const Common::String &fileName, DisplayMode mode, Video::AVIDecoder &decoder) const;
	Audio::SeekableAudioStream *openSound(const Common::String &fileName) const;

private:
	Common::FSDirectory _files;

	Common::SeekableReadStream *open(const char *directory, const Common::String &fileName) const;
};

} // End of namespace MysticPalace

#endif