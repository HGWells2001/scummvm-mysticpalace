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

#ifndef MYSTICPALACE_ACTIONPACK_VM_H
#define MYSTICPALACE_ACTIONPACK_VM_H

#include "common/array.h"
#include "common/str.h"

namespace Common {
class ReadStream;
class WriteStream;
}

namespace MysticPalace {

class ActionPackProgram;

class ActionPackVM {
public:
	enum State {
		kRunning,
		kNativeCall,
		kReturned,
		kFault
	};

	struct Value {
		enum Kind { kInteger, kString, kAddress, kGlobalAddress };
		Kind kind;
		int32 data;

		Value(int32 integer = 0) : kind(kInteger), data(integer) {}
		Value(Kind type, int32 value) : kind(type), data(value) {}
	};

	struct Progress {
		enum { kWords = 13, kBytes = 54 };
		uint32 words[kWords];
		uint16 duo;
		bool valid() const;
	};

	explicit ActionPackVM(const ActionPackProgram &program);
	// A callback owns its local stack and shares the enclosing root VM's globals.
	ActionPackVM(ActionPackVM &parent, uint32 entry);
	ActionPackVM(const ActionPackVM &) = delete;
	ActionPackVM &operator=(const ActionPackVM &) = delete;

	void reset(uint32 entry = 0);
	bool resetFunction(const Common::String &name, const Common::Array<Value> &arguments);
	State step();

	uint32 instruction() const { return _pc; }
	const Common::String &error() const { return _error; }
	const Common::String &nativeName() const;
	bool nativeArguments(uint32 count, Common::Array<Value> &arguments) const;
	bool returnFromNative(Value result);
	bool hasProgressFrame() const;
	bool getProgress(Progress &progress) const;
	bool restoreProgress(const Progress &progress);
	bool saveLevelCall(Common::WriteStream &stream) const;
	bool loadLevelCall(Common::ReadStream &stream);
	void restoreLevelCall(const ActionPackVM &saved);

private:
	struct Frame {
		uint32 base;
		uint32 returnPC;
	};

	enum { kStackWords = 1000 };

	const ActionPackProgram &_program;
	Value _stack[kStackWords];
	Value *_globals;
	Value _register101;
	Value _register102;
	uint32 _sp;
	Common::Array<Frame> _frames;
	Common::Array<int32> _offsets;
	Common::Array<int32> *_sharedOffsets;
	uint32 _pc;
	uint32 _nativeIndex;
	State _state;
	Common::String _error;

	State fault(const char *reason);
	bool push(Value value);
	bool pop(Value &value);
	int32 popOffset();
	int32 stackIndex(int32 type, int32 offset, int32 index) const;
	bool readOperand(int32 type, int32 offset, int32 index, Value &value) const;
	bool writeOperand(int32 type, int32 offset, int32 index, Value value);
	bool binary(int32 opcode, Value left, Value right, Value &result) const;
};

} // End of namespace MysticPalace

#endif
