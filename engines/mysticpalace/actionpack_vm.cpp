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

#include "mysticpalace/actionpack_vm.h"

#include "common/algorithm.h"
#include "common/stream.h"
#include "mysticpalace/actionpack_program.h"

namespace MysticPalace {
namespace {

enum Opcode {
	kPush = 0, kPop = 1, kAdd = 2, kSub = 3, kCall = 6, kRet = 7,
	kJump = 10, kJumpZero = 11, kJumpNonzero = 12, kNegate = 13,
	kSpace = 16, kExternalCall = 17, kLoadString = 18, kEqual = 19,
	kNotEqual = 20, kLess = 21, kGreater = 22, kLessEqual = 23,
	kGreaterEqual = 24, kEventHeader = 25, kAnd = 29, kLoadOffset = 31,
	kPushAddress = 32
};

enum Operand {
	kImmediate = 0, kFramePlus = 1, kFrameMinus = 2, kGlobal = 3,
	kStackPointer = 100, kRegister101 = 101, kRegister102 = 102
};

} // End of anonymous namespace

ActionPackVM::ActionPackVM(const ActionPackProgram &program) : _program(program), _globals(_stack), _sharedOffsets(&_offsets) {
	reset();
}

ActionPackVM::ActionPackVM(ActionPackVM &parent, uint32 entry)
	: _program(parent._program), _globals(parent._globals), _sharedOffsets(parent._sharedOffsets) {
	reset(entry);
}

void ActionPackVM::reset(uint32 entry) {
	for (Value &value : _stack)
		value = Value();
	_register101 = _register102 = Value();
	_sp = 0;
	_frames.clear();
	_frames.push_back(Frame{0, 0});
	if (_sharedOffsets == &_offsets)
		_offsets.clear();
	_pc = entry;
	_nativeIndex = 0;
	_state = kRunning;
	_error.clear();
}

bool ActionPackVM::resetFunction(const Common::String &name, const Common::Array<Value> &arguments) {
	if (arguments.size() > kStackWords)
		return false;

	for (const ActionPackProgram::Function &function : _program.functions()) {
		if (function.entry == 0 || function.name != name)
			continue;

		reset(function.entry);
		for (const Value &argument : arguments)
			push(argument);
		_frames.back().base = _sp;
		return true;
	}
	return false;
}

ActionPackVM::State ActionPackVM::fault(const char *reason) {
	const Common::String mnemonic = _pc < _program.instructions().size()
		? _program.mnemonics()[_program.instructions()[_pc].words[0]] : Common::String("?");
	_error = Common::String::format("ActionPack instruction %u (%s): %s", _pc, mnemonic.c_str(), reason);
	_state = kFault;
	return _state;
}

bool ActionPackVM::push(Value value) {
	if (_sp >= kStackWords)
		return false;
	_stack[_sp++] = value;
	return true;
}

bool ActionPackVM::pop(Value &value) {
	if (_sp == 0)
		return false;
	value = _stack[--_sp];
	return true;
}

int32 ActionPackVM::popOffset() {
	if (_sharedOffsets->empty())
		return 0;
	const int32 offset = _sharedOffsets->back();
	_sharedOffsets->pop_back();
	return offset;
}

int32 ActionPackVM::stackIndex(int32 type, int32 offset, int32 index) const {
	int64 address = index;
	switch (type) {
	case kFramePlus: address += int64(_frames.back().base) + offset; break;
	case kFrameMinus: address += int64(_frames.back().base) - offset; break;
	case kGlobal: address += offset; break;
	default: return -1;
	}

	return address >= 0 && address < kStackWords ? address : -1;
}

bool ActionPackVM::readOperand(int32 type, int32 offset, int32 index, Value &value) const {
	switch (type) {
	case kImmediate: value = Value(offset); return true;
	case kStackPointer: value = Value(_sp); return true;
	case kRegister101: value = _register101; return true;
	case kRegister102: value = _register102; return true;
	default:
		const int32 address = stackIndex(type, offset, index);
		if (address < 0)
			return false;
		value = (type == kGlobal ? _globals : _stack)[address];
		return true;
	}
}

bool ActionPackVM::writeOperand(int32 type, int32 offset, int32 index, Value value) {
	switch (type) {
	case kStackPointer:
		if (value.kind != Value::kInteger || value.data < 0 || value.data > kStackWords)
			return false;
		_sp = value.data;
		return true;
	case kRegister101: _register101 = value; return true;
	case kRegister102: _register102 = value; return true;
	default:
		const int32 address = stackIndex(type, offset, index);
		if (address < 0)
			return false;
		(type == kGlobal ? _globals : _stack)[address] = value;
		return true;
	}
}

bool ActionPackVM::binary(int32 opcode, Value left, Value right, Value &result) const {
	if (opcode == kEqual || opcode == kNotEqual) {
		const bool equal = left.kind == right.kind && left.data == right.data;
		result = Value(opcode == kEqual ? equal : !equal);
		return true;
	}

	if (left.kind != Value::kInteger || right.kind != Value::kInteger)
		return false;
	switch (opcode) {
	case kAdd: result = Value(int32(uint32(left.data) + uint32(right.data))); return true;
	case kSub: result = Value(int32(uint32(left.data) - uint32(right.data))); return true;
	case kLess: result = Value(left.data < right.data); return true;
	case kGreater: result = Value(left.data > right.data); return true;
	case kLessEqual: result = Value(left.data <= right.data); return true;
	case kGreaterEqual: result = Value(left.data >= right.data); return true;
	case kAnd: result = Value(left.data != 0 && right.data != 0); return true;
	default: return false;
	}
}

ActionPackVM::State ActionPackVM::step() {
	if (_state != kRunning)
		return _state;
	if (_pc >= _program.instructions().size())
		return fault("program counter out of range");

	const int32 *words = _program.instructions()[_pc].words;
	const int32 opcode = words[0];
	Value left, right, result;

	switch (opcode) {
	case kPush:
		if (!readOperand(words[1], words[2], popOffset(), result) || !push(result))
			return fault("invalid push");
		break;
	case kPop:
		if (!pop(result) || !writeOperand(words[1], words[2], popOffset(), result))
			return fault("invalid pop");
		break;
	case kAdd:
	case kSub:
		// Tagged form writes the destination register directly. The other
		// form uses the top two stack values.
		if (words[1] >= 0) {
			if (!readOperand(words[1], 0, 0, left) ||
			    !readOperand(words[2], words[3], popOffset(), right) ||
			    !binary(opcode, left, right, result) ||
			    !writeOperand(words[1], 0, 0, result))
				return fault("invalid typed arithmetic");
			break;
		}
		// Fall through
	case kEqual:
	case kNotEqual:
	case kLess:
	case kGreater:
	case kLessEqual:
	case kGreaterEqual:
	case kAnd:
		if (!pop(right) || !pop(left) || !binary(opcode, left, right, result) || !push(result))
			return fault("invalid binary operands");
		break;
	case kNegate:
		if (!pop(left) || left.kind != Value::kInteger || !push(Value(int32(0U - uint32(left.data)))))
			return fault("invalid negation");
		break;
	case kCall:
		if (_frames.size() >= kStackWords || uint32(words[1]) >= _program.instructions().size())
			return fault("invalid call target or frame depth");
		_frames.push_back(Frame{_sp, _pc + 1});
		_pc = words[1];
		return _state;
	case kRet:
		if (_frames.size() == 1) {
			_state = kReturned;
			return _state;
		}
		_pc = _frames.back().returnPC;
		_frames.pop_back();
		return _state;
	case kJump:
	case kJumpZero:
	case kJumpNonzero:
		if (opcode != kJump) {
			if (!pop(left) || left.kind != Value::kInteger)
				return fault("invalid branch condition");
			if ((left.data == 0) != (opcode == kJumpZero))
				break;
		}
		if (uint32(words[1]) >= _program.instructions().size())
			return fault("invalid jump target");
		_pc = words[1];
		return _state;
	case kSpace:
		if (words[1] < 0 || uint32(words[1]) > kStackWords - _sp)
			return fault("stack reservation exceeds capacity");
		_sp += words[1];
		break;
	case kLoadString:
		if (uint32(words[1]) >= _program.symbols().size() || !push(Value(Value::kString, words[1])))
			return fault("invalid string reference");
		break;
	case kExternalCall:
		if (uint32(words[1]) >= _program.functions().size())
			return fault("invalid native function");
		_nativeIndex = words[1];
		_state = kNativeCall;
		return _state;
	case kLoadOffset:
		if (!pop(left) || left.kind != Value::kInteger || _sharedOffsets->size() >= kStackWords)
			return fault("invalid array index");
		_sharedOffsets->push_back(int32(uint32(left.data) * uint32(words[1])));
		break;
	case kPushAddress: {
		const int32 address = stackIndex(words[1], words[2], popOffset());
		if (address < 0 || !push(Value(words[1] == kGlobal ? Value::kGlobalAddress : Value::kAddress, address)))
			return fault("invalid address");
		break;
	}
	case kEventHeader:
		break;
	default:
		return fault("opcode is not implemented");
	}

	++_pc;
	return _state;
}

const Common::String &ActionPackVM::nativeName() const {
	static const Common::String empty;
	return _state == kNativeCall ? _program.functions()[_nativeIndex].name : empty;
}

bool ActionPackVM::nativeArguments(uint32 count, Common::Array<Value> &arguments) const {
	if (_state != kNativeCall || count > _sp)
		return false;
	arguments.clear();
	for (uint32 i = _sp - count; i < _sp; ++i)
		arguments.push_back(_stack[i]);
	return true;
}

bool ActionPackVM::returnFromNative(Value result) {
	if (_state != kNativeCall)
		return false;
	if (!push(result)) {
		fault("native result exceeds stack capacity");
		return false;
	}
	++_pc;
	_state = kRunning;
	return true;
}

bool ActionPackVM::Progress::valid() const {
	for (uint32 i = 1; i < kWords; ++i) {
		if (words[i] > 1)
			return false;
	}
	return true;
}

bool ActionPackVM::hasProgressFrame() const {
	if (_globals != _stack || _state != kNativeCall || _frames.size() < 2)
		return false;
	const uint32 base = _frames.back().base;
	return base > 14 && base + 2 < _sp && _stack[base + 2].kind == Value::kInteger;
}

bool ActionPackVM::getProgress(Progress &progress) const {
	if (!hasProgressFrame())
		return false;

	for (uint32 i = 0; i < Progress::kWords; ++i) {
		const Value &value = _globals[i + 1];
		if (value.kind != Value::kInteger)
			return false;
		progress.words[i] = static_cast<uint32>(value.data);
	}
	const Value &duo = _globals[14];
	if (duo.kind != Value::kInteger)
		return false;
	progress.duo = static_cast<uint16>(duo.data);
	return progress.valid();
}

bool ActionPackVM::restoreProgress(const Progress &progress) {
	if (!hasProgressFrame() || !progress.valid())
		return false;
	if (_globals[14].kind != Value::kInteger)
		return false;

	int32 solved = 0;
	for (uint32 i = 0; i < Progress::kWords; ++i) {
		_globals[i + 1] = Value(static_cast<int32>(progress.words[i]));
		if (i != 0 && progress.words[i] == 1)
			++solved;
	}
	const uint32 duo = (static_cast<uint32>(_globals[14].data) & 0xffff0000) | progress.duo;
	_globals[14] = Value(static_cast<int32>(duo));

	// The native 54-byte file omits main's local completion counter even
	// though it controls both reward selection and the finale.
	_stack[_frames.back().base + 2] = Value(solved);
	return true;
}

bool ActionPackVM::saveLevelCall(Common::WriteStream &stream) const {
	if (_globals != _stack || nativeName() != "PlayAPLevel")
		return false;
	stream.writeUint32LE(_pc);
	stream.writeUint32LE(_sp);
	stream.writeUint16LE(_frames.size());
	for (const Frame &frame : _frames) {
		stream.writeUint16LE(frame.base);
		stream.writeUint32LE(frame.returnPC);
	}
	stream.writeUint16LE(_offsets.size());
	for (int32 offset : _offsets)
		stream.writeSint32LE(offset);
	const auto writeValue = [&stream](const Value &value) {
		stream.writeByte(value.kind);
		stream.writeSint32LE(value.data);
	};
	writeValue(_register101);
	writeValue(_register102);
	for (const Value &value : _stack)
		writeValue(value);
	return !stream.err();
}

bool ActionPackVM::loadLevelCall(Common::ReadStream &stream) {
	assert(_globals == _stack);
	_pc = stream.readUint32LE();
	_sp = stream.readUint32LE();
	const auto &instructions = _program.instructions();
	if (_pc >= instructions.size() || !_sp || _sp > kStackWords || instructions[_pc].words[0] != kExternalCall)
		return false;
	_nativeIndex = instructions[_pc].words[1];
	_state = kNativeCall;
	if (_nativeIndex >= _program.functions().size() || nativeName() != "PlayAPLevel")
		return false;
	const uint16 frameCount = stream.readUint16LE();
	if (!frameCount || frameCount > kStackWords)
		return false;
	_frames.resize(frameCount);
	for (Frame &frame : _frames) {
		frame.base = stream.readUint16LE();
		frame.returnPC = stream.readUint32LE();
		if (frame.base >= kStackWords || frame.returnPC >= instructions.size())
			return false;
	}
	const uint16 offsetCount = stream.readUint16LE();
	if (offsetCount > kStackWords)
		return false;
	_offsets.resize(offsetCount);
	for (int32 &offset : _offsets)
		offset = stream.readSint32LE();
	const auto readValue = [this, &stream](Value &value) {
		const uint8 kind = stream.readByte();
		const int32 data = stream.readSint32LE();
		if (kind > Value::kGlobalAddress ||
		    (kind == Value::kString && uint32(data) >= _program.symbols().size()) ||
		    (kind >= Value::kAddress && uint32(data) >= kStackWords))
			return false;
		value = Value(static_cast<Value::Kind>(kind), data);
		return true;
	};
	if (!readValue(_register101) || !readValue(_register102))
		return false;
	for (Value &value : _stack) {
		if (!readValue(value))
			return false;
	}
	return !stream.err() && !stream.eos() && _stack[_sp - 1].kind == Value::kString;
}

void ActionPackVM::restoreLevelCall(const ActionPackVM &saved) {
	assert(_globals == _stack && saved._globals == saved._stack && &_program == &saved._program);
	Common::copy(saved._stack, saved._stack + kStackWords, _stack);
	_register101 = saved._register101;
	_register102 = saved._register102;
	_sp = saved._sp;
	_frames = saved._frames;
	_offsets = saved._offsets;
	_pc = saved._pc;
	_nativeIndex = saved._nativeIndex;
	_state = saved._state;
	_error.clear();
}

} // End of namespace MysticPalace
