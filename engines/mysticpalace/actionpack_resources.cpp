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

#include "mysticpalace/actionpack_resources.h"

#include "audio/decoders/wave.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "image/bmp.h"
#include "mysticpalace/actionpack_program.h"
#include "mysticpalace/actionpack_project.h"
#include "video/avi_decoder.h"

namespace MysticPalace {

ActionPackResources::ActionPackResources(const Common::FSNode &root) : _files(root, 3) {}

Common::SeekableReadStream *ActionPackResources::open(const char *directory, const Common::String &fileName) const {
	if (fileName.empty() || fileName == "." || fileName == ".." ||
	    fileName.contains('/') || fileName.contains('\\') || fileName.contains(':'))
		return nullptr;

	const Common::Path path = Common::Path("Mystery").appendComponent(directory).appendComponent(fileName);
	return _files.createReadStreamForMember(path);
}

bool ActionPackResources::loadProgram(ActionPackProgram &program) const {
	Common::ScopedPtr<Common::SeekableReadStream> stream(open("Data", "ActionPack.API"));
	return stream && program.load(*stream);
}

bool ActionPackResources::loadProject(const Common::String &fileName, ActionPackProject &project) const {
	Common::ScopedPtr<Common::SeekableReadStream> stream(open("Levels", fileName));
	return stream && project.load(*stream);
}

bool ActionPackResources::loadBitmap(const Common::String &fileName, DisplayMode mode, Image::BitmapDecoder &decoder) const {
	Common::String name = fileName;
	if (mode == kTrueColor && name.hasSuffixIgnoreCase(".p08"))
		name = name.substr(0, name.size() - 4) + ".P24";

	Common::ScopedPtr<Common::SeekableReadStream> stream(open("Pictures", name));
	return stream && decoder.loadStream(*stream);
}

bool ActionPackResources::loadVideo(const Common::String &fileName, DisplayMode mode, Video::AVIDecoder &decoder) const {
	Common::String name = fileName;
	if (mode == kTrueColor && name.hasSuffixIgnoreCase(".avi"))
		name = name.substr(0, name.size() - 4) + "X.avi";

	Common::SeekableReadStream *stream = open("Data", name);
	return stream && decoder.loadStream(stream);
}

Audio::SeekableAudioStream *ActionPackResources::openSound(const Common::String &fileName) const {
	Common::SeekableReadStream *stream = open("Data", fileName);
	return stream ? Audio::makeWAVStream(stream, DisposeAfterUse::YES) : nullptr;
}

} // End of namespace MysticPalace