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

#ifndef MYSTICPALACE_ACTIONPACK_PROGRAM_H
#define MYSTICPALACE_ACTIONPACK_PROGRAM_H

#include "common/array.h"
#include "common/str.h"

namespace Common {
class SeekableReadStream;
}

namespace MysticPalace {

class ActionPackProgram {
public:
	struct Instruction {
		int32 words[10];
	};

	struct Function {
		Common::String name;
		uint32 entry;
	};

	// On failure the previous program remains available.
	bool load(Common::SeekableReadStream &stream);

	const Common::Array<Common::String> &mnemonics() const { return _mnemonics; }
	const Common::Array<Instruction> &instructions() const { return _instructions; }
	const Common::Array<Function> &functions() const { return _functions; }
	const Common::Array<Common::String> &symbols() const { return _symbols; }

private:
	Common::Array<Common::String> _mnemonics;
	Common::Array<Instruction> _instructions;
	Common::Array<Function> _functions;
	Common::Array<Common::String> _symbols;
};

} // End of namespace MysticPalace

#endif