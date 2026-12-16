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

#include "mysticpalace/mysticpalace.h"

#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/util.h"
#include "engines/util.h"
#include "graphics/surface.h"
#include "graphics/cursorman.h"
#include "mysticpalace/actionpack_level.h"

namespace MysticPalace {

static const uint32 kDisplayWidth = 640;
static const uint32 kDisplayHeight = 480;
static const uint32 kVideoFPS = 15;
static const uint32 kSaveTag = MKTAG('M', 'P', 'A', 'L');
static const uint16 kSaveVersion = 1;
static const uint32 kSceneNameMax = 30;

MysticPalaceEngine::MysticPalaceEngine(OSystem *system) : Engine(system) {}

bool MysticPalaceEngine::hasFeature(EngineFeature feature) const {
	return feature == kSupportsReturnToLauncher || feature == kSupportsSavingDuringRuntime ||
	       feature == kSupportsLoadingDuringRuntime;
}

bool MysticPalaceEngine::canSaveGameStateCurrently(Common::U32String *) {
	return _menuVM && _menuVM->hasProgressFrame() && _menuLevel->isStableScene(_menuLevel->sceneName());
}

bool MysticPalaceEngine::canLoadGameStateCurrently(Common::U32String *) {
	return canSaveGameStateCurrently();
}

Common::Error MysticPalaceEngine::saveGameStream(Common::WriteStream *stream, bool) {
	ActionPackVM::Progress progress;
	if (!canSaveGameStateCurrently() || !_menuVM->getProgress(progress))
		return Common::kWritingFailed;

	const auto &scene = _menuLevel->sceneName();
	if (scene.empty() || scene.size() > kSceneNameMax)
		return Common::kWritingFailed;

	stream->writeUint32BE(kSaveTag);
	stream->writeUint16LE(kSaveVersion);
	stream->writeByte(scene.size());
	stream->write(scene.c_str(), scene.size());
	for (uint32 word : progress.words)
		stream->writeUint32LE(word);
	stream->writeUint16LE(progress.duo);
	return stream->err() ? Common::kWritingFailed : Common::kNoError;
}

Common::Error MysticPalaceEngine::loadGameStream(Common::SeekableReadStream *stream) {
	if (!canLoadGameStateCurrently() || stream->readUint32BE() != kSaveTag ||
	    stream->readUint16LE() != kSaveVersion)
		return Common::kReadingFailed;

	const uint32 length = stream->readByte();
	char sceneName[kSceneNameMax];
	if (!length || length > sizeof(sceneName) || stream->read(sceneName, length) != length)
		return Common::kReadingFailed;

	const Common::String scene(sceneName, length);
	ActionPackVM::Progress progress;
	for (uint32 &word : progress.words)
		word = stream->readUint32LE();
	progress.duo = stream->readUint16LE();

	ActionPackVM::Progress previous;
	if (stream->err() || stream->eos() || !progress.valid() || !_menuLevel->isStableScene(scene) ||
	    !_menuVM->getProgress(previous) || !_menuLevel->enterScene(scene) ||
	    !_menuVM->restoreProgress(progress))
		return Common::kReadingFailed;
	debug(1, "Mystic Palace: restored progress at %s", scene.c_str());
	return Common::kNoError;
}

Common::Error MysticPalaceEngine::run() {
	_startupSlot = ConfMan.hasKey("save_slot") ? ConfMan.getInt("save_slot") : -1;
	const Common::FSNode root(ConfMan.getPath("path"));
	const ActionPackResources resources(root);
	if (!resources.loadProgram(_program))
		return Common::Error(Common::kReadingFailed, "ActionPack.API");

	const Graphics::PixelFormat rgb565(2, 5, 6, 5, 0, 11, 5, 0, 0);
	initGraphics(kDisplayWidth, kDisplayHeight, &rgb565);
	_mouse = _eventMan->getMousePos();
	ActionPackVM vm(_program);
	const bool cursorWasVisible = CursorMan.isVisible();
	CursorMan.showMouse(false);
	const Common::Error status = runScript(resources, vm, nullptr);
	CursorMan.showMouse(cursorWasVisible);
	if (status.getCode() != Common::kNoError)
		debug(1, "Mystic Palace: %s", status.getDesc().c_str());
	return status;
}

bool MysticPalaceEngine::setPlayerValue(const Common::String &name, int32 value) {
	if (name == "SetShieldValue")
		_player.shield = value;
	else if (name == "SetShieldIncrement")
		_player.shieldIncrement = value;
	else if (name == "SetGeneratorValue")
		_player.generator = value;
	else if (name == "SetGeneratorIncrement")
		_player.generatorIncrement = value;
	else if (name == "APISetGeneratorDecrementShoot")
		_player.generatorDecrementShoot = value;
	else if (name == "SetSmartbombs")
		_player.smartbombs = value;
	else
		return false;
	return true;
}

Common::Error MysticPalaceEngine::runScript(const ActionPackResources &resources, ActionPackVM &vm, ActionPackLevel *level) {
	bool progressOpen = false;
	while (!shouldQuit()) {
		switch (vm.step()) {
		case ActionPackVM::kRunning:
			continue;
		case ActionPackVM::kReturned:
			return Common::kNoError;
		case ActionPackVM::kFault:
			return Common::Error(Common::kReadingFailed, vm.error());
		case ActionPackVM::kNativeCall:
			break;
		}

		const Common::String name = vm.nativeName();
		Common::Array<ActionPackVM::Value> args;
		int32 result = 1;
		if (name == "srand") {
			TimeDate time;
			_system->getTimeAndDate(time);
			_randomState = ConfMan.hasKey("random_seed") ? ConfMan.getInt("random_seed") :
				static_cast<uint32>(Common::DateTime::dateTimeToInt64(time));
			result = 0;
		} else if (name == "rand" && vm.nativeArguments(2, args) &&
		           args[0].kind == ActionPackVM::Value::kInteger && args[1].kind == ActionPackVM::Value::kInteger) {
			// Mystery.exe uses the MSVCRT generator and scales to [min, max]
			// by dividing by RAND_MAX before truncating toward zero.
			_randomState = _randomState * 214013U + 2531011U;
			const uint32 sample = (_randomState >> 16) & 0x7fff;
			const int32 span = static_cast<int32>(uint32(args[1].data) - uint32(args[0].data));
			const int64 scaled = static_cast<int64>((sample / 32767.0) * span);
			result = static_cast<int32>(uint32(args[0].data) + uint32(scaled));
		} else if (name == "APIopen" && vm.nativeArguments(3, args)) {
			progressOpen = canSaveGameStateCurrently() && args[0].kind == ActionPackVM::Value::kString &&
				uint32(args[0].data) < _program.symbols().size() &&
				_program.symbols()[args[0].data].equalsIgnoreCase("c:\\Mystery.sav") &&
				args[1].kind == ActionPackVM::Value::kInteger && args[1].data == 0x8102 &&
				args[2].kind == ActionPackVM::Value::kInteger && args[2].data == 0xffff;
			result = progressOpen ? 1 : -1;
		} else if ((name == "APIread" || name == "APIwrite") && vm.nativeArguments(3, args)) {
			result = -1;
			if (progressOpen && args[0].kind == ActionPackVM::Value::kInteger && args[0].data == 1 &&
			    args[1].kind == ActionPackVM::Value::kGlobalAddress && args[1].data == 1 &&
			    args[2].kind == ActionPackVM::Value::kInteger && args[2].data == ActionPackVM::Progress::kBytes) {
				const bool ok = name == "APIread" ? loadGameDialog() : saveGameDialog();
				result = ok ? ActionPackVM::Progress::kBytes : 0;
			}
		} else if (name == "APIclose" && vm.nativeArguments(1, args)) {
			progressOpen = false;
			result = 0;
		} else if (name == "APISetObjectPos" && vm.nativeArguments(3, args) &&
		    args[0].kind == ActionPackVM::Value::kString && uint32(args[0].data) < _program.symbols().size() &&
		    args[1].kind == ActionPackVM::Value::kInteger && args[2].kind == ActionPackVM::Value::kInteger) {
			result = level && level->setObjectPosition(_program.symbols()[args[0].data], args[1].data, args[2].data);
		} else if (name == "APIEnableObject" && vm.nativeArguments(2, args) &&
		           args[0].kind == ActionPackVM::Value::kInteger && args[1].kind == ActionPackVM::Value::kString &&
		           uint32(args[1].data) < _program.symbols().size()) {
			result = level && level->enableObject(_program.symbols()[args[1].data], args[0].data);
		} else if (name == "APIDEBUGPrint" && vm.nativeArguments(2, args)) {
			// The shipped Mystery.exe returns 1 without printing.
			result = 1;
		} else if (vm.nativeArguments(1, args) && args[0].kind == ActionPackVM::Value::kString &&
		    uint32(args[0].data) < _program.symbols().size()) {
			const Common::String &arg = _program.symbols()[args[0].data];
			if (name == "PlayAPLevel") {
				const Common::Error status = playLevel(resources, vm, arg, result);
				if (status.getCode() != Common::kNoError || shouldQuit())
					return status;
			} else if (name == "APIPlaySound") {
				result = level && level->playSound(*_mixer, arg) ? 1 : 0;
			} else if (name == "APISetShootType") {
				result = level && level->setShotType(arg) ? 1 : 0;
			} else if (name == "APISetScene" && level) {
				result = level->enterScene(arg) ? 1 : 0;
			} else {
				return Common::Error(Common::kUnknownError, "ActionPack unimplemented host call: " + name);
			}
		} else if (name == "APIResetTimer" && !args.empty() && args[0].kind == ActionPackVM::Value::kInteger) {
			result = level && level->resetTimer(args[0].data, getTotalPlayTime()) ? 1 : 0;
		} else if (name == "APIEndPlaying" && !args.empty() && args[0].kind == ActionPackVM::Value::kInteger) {
			result = level ? 1 : 0;
			if (level)
				level->end(args[0].data);
		} else if (args.empty() || args[0].kind != ActionPackVM::Value::kInteger ||
		           !setPlayerValue(name, args[0].data)) {
			return Common::Error(Common::kUnknownError, "ActionPack unimplemented or invalid host call: " + name);
		}

		if (!vm.returnFromNative(result))
			return Common::Error(Common::kReadingFailed, vm.error());
	}
	return Common::kNoError;
}

Common::Error MysticPalaceEngine::playLevel(const ActionPackResources &resources, ActionPackVM &vm,
		const Common::String &name, int32 &result) {
	ActionPackLevel level(resources);
	if (!level.load(name, ActionPackResources::kTrueColor))
		return Common::Error(Common::kReadingFailed, "ActionPack could not open level: " + name);

	if (!level.playBackground(*_mixer))
		return Common::Error(Common::kReadingFailed, "ActionPack could not open background sound for " + name);

	debug(1, "Mystic Palace: entered %s", name.c_str());
	const bool isMenu = name.equalsIgnoreCase("menu.prj");
	if (isMenu) {
		_menuVM = &vm;
		_menuLevel = &level;
	}
	Common::Error status = Common::kNoError;
	if (isMenu && _startupSlot >= 0) {
		const int slot = _startupSlot;
		_startupSlot = -1;
		status = loadGameState(slot);
	}
	if (status.getCode() == Common::kNoError)
		status = levelLoop(resources, vm, level, result);
	if (isMenu) {
		_menuVM = nullptr;
		_menuLevel = nullptr;
	}
	level.stopSounds(*_mixer);
	if (status.getCode() == Common::kNoError && !shouldQuit())
		debug(2, "Mystic Palace: left %s with result %d", name.c_str(), result);
	return status;
}

Common::Error MysticPalaceEngine::levelLoop(const ActionPackResources &resources, ActionPackVM &vm,
		ActionPackLevel &level, int32 &result) {
	uint32 previousTime = getTotalPlayTime();
	uint32 frameTime = 0;
	bool frameAdvanced = true;
	bool repeatFrameEvents = false;
	draw(level);

	while (!shouldQuit()) {
		Common::Event event;
		bool pressed = false;
		bool pointerMoved = false;
		Common::Point click;
		while (_eventMan->pollEvent(event)) {
			if (event.type == Common::EVENT_MOUSEMOVE || event.type == Common::EVENT_LBUTTONDOWN) {
				_mouse = event.mouse;
				pointerMoved = true;
				debug(3, "Mystic Palace: pointer at %d,%d", _mouse.x, _mouse.y);
			}
			if (event.type == Common::EVENT_LBUTTONDOWN) {
				pressed = true;
				click = event.mouse;
			}
			if (event.type == Common::EVENT_KEYDOWN && event.kbd.keycode == Common::KEYCODE_ESCAPE) {
				result = 1;
				return Common::kNoError;
			}
			if (event.type == Common::EVENT_KEYDOWN && event.kbd.keycode == Common::KEYCODE_F5)
				openMainMenuDialog();
			if (event.type == Common::EVENT_SCREEN_CHANGED)
				draw(level);
			if (pressed || event.type == Common::EVENT_MOUSEMOVE || shouldQuit())
				break;
		}
		if (shouldQuit())
			break;

		const uint32 testedFrame = level.frame();
		const uint32 testedScene = level.sceneGeneration();
		bool repositioned = false;
		for (uint32 position = 0; const auto *trigger = level.eventAt(position); ++position) {
			Common::Point pointer = trigger->trigger == ActionPackProject::Event::kClick && pressed ? click : _mouse;
			if (level.usesVideoCoordinates()) {
				pointer.x -= (int(kDisplayWidth) - level.surface()->w) / 2;
				pointer.y -= (int(kDisplayHeight) - level.surface()->h) / 2;
			}
			const uint32 eventTime = getTotalPlayTime();
			auto matched = trigger->matches(testedFrame, frameAdvanced, pressed, pointer.x, pointer.y, true);
			if (matched == ActionPackProject::Event::kNeedsTimer) {
				matched = level.timerReady(trigger->region[0], trigger->region[1], eventTime) ?
					ActionPackProject::Event::kMatched : ActionPackProject::Event::kNoMatch;
			}
			if (matched == ActionPackProject::Event::kNoMatch)
				continue;
			if (matched != ActionPackProject::Event::kMatched)
				return Common::Error(Common::kUnknownError, "ActionPack unimplemented trigger: " + trigger->name);

			switch (level.apply(*trigger, eventTime)) {
			case ActionPackLevel::kTimerReset:
				break;
			case ActionPackLevel::kChanged:
				// An exact-frame seek to itself makes the original scan this
				// frame again on the next video tick, even though its image stays.
				if (trigger->trigger == ActionPackProject::Event::kExactFrame &&
				    level.frame() == testedFrame && level.sceneGeneration() == testedScene)
					repeatFrameEvents = true;
				repositioned = true;
				break;
			case ActionPackLevel::kEndLevel:
				result = ActionPackLevel::kCompletedLevel;
				return Common::kNoError;
			case ActionPackLevel::kInvokeScript: {
				if (trigger->callback.empty())
					break;
				repositioned = true;
				ActionPackVM callback(vm, 0);
				if (!callback.resetFunction(trigger->callback, {}))
					return Common::Error(Common::kReadingFailed, "ActionPack missing callback: " + trigger->callback);
				const Common::Error status = runScript(resources, callback, &level);
				if (status.getCode() != Common::kNoError || shouldQuit())
					return status;
				if (level.ended()) {
					result = level.result();
					return Common::kNoError;
				}
				break;
			}
			case ActionPackLevel::kPlaySound:
				debug(2, "Mystic Palace: event sound %s at frame %u", trigger->targetSound.c_str(), testedFrame);
				if (!level.playSound(*_mixer, trigger->targetSound, ActionPackLevel::kEventEffect))
					return Common::Error(Common::kReadingFailed, "ActionPack could not play event sound: " + trigger->targetSound);
				break;
			case ActionPackLevel::kInvalidTarget:
			case ActionPackLevel::kUnsupportedAction:
				return Common::Error(Common::kUnknownError, "ActionPack invalid or unimplemented event: " + trigger->name);
			}
		}

		if (level.atVideoEnd()) {
			result = 0;
			return Common::kNoError;
		}

		const uint32 now = getTotalPlayTime();
		frameTime += MIN<uint32>(now - previousTime, 1000) * kVideoFPS;
		previousTime = now;
		frameAdvanced = level.frame() != testedFrame || level.sceneGeneration() != testedScene;
		if (frameAdvanced)
			repeatFrameEvents = false;
		if (repositioned || frameAdvanced || (pointerMoved && level.usesVideoCoordinates()))
			draw(level);

		if (!frameAdvanced && frameTime >= 1000) {
			frameTime -= 1000;
			const auto next = repeatFrameEvents ? ActionPackLevel::kStationary : level.advance();
			if (next == ActionPackLevel::kFinished) {
				result = 0;
				return Common::kNoError;
			}
			if (next == ActionPackLevel::kVideoError)
				return Common::Error(Common::kReadingFailed, "ActionPack could not decode a video frame");
			frameAdvanced = repeatFrameEvents || next != ActionPackLevel::kStationary;
			if (next == ActionPackLevel::kFrameReady || (next == ActionPackLevel::kStationary && level.usesVideoCoordinates()))
				draw(level);
		}

		_system->delayMillis(frameTime < 1000 ? 5 : 1);
	}
	return Common::kNoError;
}

void MysticPalaceEngine::draw(ActionPackLevel &level) {
	const Graphics::Surface *surface = level.surface();
	if (!surface)
		return;

	const Graphics::PixelFormat format = _system->getScreenFormat();
	if (_canvas.w != kDisplayWidth || _canvas.h != kDisplayHeight || _canvas.format != format)
		_canvas.create(kDisplayWidth, kDisplayHeight, format);

	const int x = (int(kDisplayWidth) - surface->w) / 2;
	const int y = (int(kDisplayHeight) - surface->h) / 2;
	if (x < 0 || y < 0)
		return;

	_canvas.clear();
	Graphics::ManagedSurface area(_canvas, Common::Rect(x, y, x + surface->w, y + surface->h));
	if (surface->format == format) {
		area.blitFrom(*surface);
	} else {
		Graphics::Surface *converted = surface->convertTo(format, level.palette());
		area.blitFrom(*converted);
		converted->free();
		delete converted;
	}

	level.drawOverlays(area, Common::Point(_mouse.x - x, _mouse.y - y), getTotalPlayTime());
	_system->copyRectToScreen(_canvas.getPixels(), _canvas.pitch, 0, 0, _canvas.w, _canvas.h);
	_system->updateScreen();
}

} // End of namespace MysticPalace
