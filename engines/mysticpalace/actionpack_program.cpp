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

#include "mysticpalace/actionpack_program.h"

#include "common/endian.h"
#include "common/stream.h"

namespace MysticPalace {

static uint64 remaining(Common::SeekableReadStream &stream) {
	const int64 position = stream.pos();
	const int64 size = stream.size();
	return position >= 0 && size >= position ? size - position : 0;
}

static bool readName(Common::SeekableReadStream &stream, uint32 width, Common::String &name) {
	char bytes[260];
	assert(width <= sizeof(bytes));
	if (stream.read(bytes, width) != width)
		return false;
	const char *end = static_cast<const char *>(memchr(bytes, 0, width));
	if (!end)
		return false;
	name = Common::String(bytes, end);
	return true;
}

static void fixTurmReset(Common::Array<ActionPackProgram::Instruction> &instructions,
		const Common::Array<ActionPackProgram::Function> &functions) {
	const uint32 resetEntry = 27691;
	if (instructions.size() <= resetEntry + 4)
		return;

	for (const auto &function : functions) {
		if (function.entry != resetEntry || function.name != "ResetTurm")
			continue;

		const auto &resetPegs = instructions[resetEntry].words;
		const auto &pushZero = instructions[resetEntry + 2].words;
		auto &clearState = instructions[resetEntry + 3].words;
		const auto &redraw = instructions[resetEntry + 4].words;
		if (resetPegs[0] == 6 && resetPegs[1] == 26660 &&
		    pushZero[0] == 0 && pushZero[1] == 0 && pushZero[2] == 0 &&
		    clearState[0] == 1 && clearState[1] == 3 && clearState[2] == 28 &&
		    redraw[0] == 6 && redraw[1] == 26666) {
			// InitTurmVariablen already clears 28 when it resets the pegs.
			// Clear the held disc in 32 before InitTurm redraws the board.
			clearState[2] = 32;
		}
		return;
	}
}

static void fixFallShuffle(Common::Array<ActionPackProgram::Instruction> &instructions,
		const Common::Array<ActionPackProgram::Function> &functions) {
	const uint32 shiftEntry = 6546;
	const uint32 lastPairTest = 6654;
	if (instructions.size() <= 6709)
		return;

	for (const auto &function : functions) {
		if (function.entry != shiftEntry || function.name != "schiebhoch")
			continue;

		const auto &argument = instructions[lastPairTest].words;
		auto &pair = instructions[lastPairTest + 1].words;
		const auto &compare = instructions[lastPairTest + 2].words;
		const auto &skipShift = instructions[lastPairTest + 3].words;
		const auto &firstColumn = instructions[lastPairTest + 4].words;
		if (argument[0] == 0 && argument[1] == 2 && argument[2] == 1 &&
		    pair[0] == 0 && pair[1] == 0 && pair[2] == 1 &&
		    compare[0] == 19 && skipShift[0] == 11 && skipShift[1] == 6708 &&
		    firstColumn[0] == 0 && firstColumn[1] == 0 && firstColumn[2] == 2) {
			// The previous branch already handles pair 1. This one shifts
			// columns 2 and 3 up before the shuffle inserts an unequal pair.
			pair[2] = 2;
		}
		return;
	}
}

bool ActionPackProgram::load(Common::SeekableReadStream &stream) {
	static const char signature[] = "ActionPackCompiler - Datenfile\r\nV2.00\r\n";
	static const uint32 instructionWords = 10;
	static const uint32 mnemonicWidth = 10;
	static const uint32 symbolWidth = 260;
	byte header[0x1a0];
	if (!stream.seek(0) || stream.read(header, sizeof(header)) != sizeof(header) ||
	    memcmp(header, signature, sizeof(signature) - 1) != 0 ||
	    READ_LE_UINT32(header + 0xc8) != 2 || remaining(stream) < 16)
		return false;

	const uint32 instructionCount = stream.readUint32LE();
	const uint32 words = stream.readUint32LE();
	const uint32 mnemonicCount = stream.readUint32LE();
	const uint32 width = stream.readUint32LE();
	const uint64 programBytes = uint64(mnemonicCount) * mnemonicWidth + uint64(instructionCount) * instructionWords * 4;
	if (words != instructionWords || width != mnemonicWidth || !mnemonicCount || !instructionCount ||
	    programBytes + 8 > remaining(stream))
		return false;

	ActionPackProgram loaded;
	loaded._mnemonics.resize(mnemonicCount);
	for (Common::String &mnemonic : loaded._mnemonics) {
		if (!readName(stream, mnemonicWidth, mnemonic) || mnemonic.empty())
			return false;
	}

	loaded._instructions.resize(instructionCount);
	for (Instruction &instruction : loaded._instructions) {
		byte record[instructionWords * 4];
		if (stream.read(record, sizeof(record)) != sizeof(record))
			return false;
		for (uint32 i = 0; i < instructionWords; ++i)
			instruction.words[i] = static_cast<int32>(READ_LE_UINT32(record + i * 4));
		if (instruction.words[0] < 0 || uint32(instruction.words[0]) >= mnemonicCount)
			return false;
	}

	const uint32 functionCount = stream.readUint32LE();
	if (remaining(stream) < uint64(functionCount) * (symbolWidth + 4) + 4)
		return false;
	loaded._functions.resize(functionCount);
	for (Function &function : loaded._functions) {
		if (!readName(stream, symbolWidth, function.name) || function.name.empty())
			return false;
		function.entry = stream.readUint32LE();
		if (function.entry >= instructionCount)
			return false;
	}

	const uint32 symbolCount = stream.readUint32LE();
	if (remaining(stream) != uint64(symbolCount) * symbolWidth)
		return false;
	loaded._symbols.resize(symbolCount);
	for (Common::String &symbol : loaded._symbols) {
		if (!readName(stream, symbolWidth, symbol))
			return false;
	}

	if (stream.err())
		return false;
	fixTurmReset(loaded._instructions, loaded._functions);
	fixFallShuffle(loaded._instructions, loaded._functions);
	_mnemonics.swap(loaded._mnemonics);
	_instructions.swap(loaded._instructions);
	_functions.swap(loaded._functions);
	_symbols.swap(loaded._symbols);
	return true;
}

} // End of namespace MysticPalace
