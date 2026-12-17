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

#ifndef MYSTICPALACE_ENGINE_H
#define MYSTICPALACE_ENGINE_H

#include "engines/engine.h"
#include "common/ptr.h"
#include "graphics/managed_surface.h"
#include "mysticpalace/actionpack_program.h"
#include "mysticpalace/actionpack_vm.h"

namespace MysticPalace {

class ActionPackLevel;
class ActionPackResources;

class MysticPalaceEngine final : public Engine {
public:
	explicit MysticPalaceEngine(OSystem *system);
	~MysticPalaceEngine() override;

	Common::Error run() override;
	bool hasFeature(EngineFeature feature) const override;
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canSaveAutosaveCurrently() override { return false; }
	Common::Error saveGameStream(Common::WriteStream *stream, bool isAutosave) override;
	Common::Error loadGameStream(Common::SeekableReadStream *stream) override;

private:
	struct LevelClock {
		uint32 frameTime = 0;
		bool frameAdvanced = true;
		bool repeatFrameEvents = false;
	};
	struct SavedGame;
	ActionPackProgram _program;
	Common::Point _mouse;
	const ActionPackResources *_resources = nullptr;
	ActionPackVM *_activeVM = nullptr;
	ActionPackLevel *_activeLevel = nullptr;
	LevelClock *_activeClock = nullptr;
	Common::ScopedPtr<SavedGame> _resume;
	uint32 _randomState = 1;
	Graphics::ManagedSurface _canvas;

	struct PlayerState {
		int32 shield = 0;
		int32 shieldIncrement = 0;
		int32 generator = 0;
		int32 generatorIncrement = 0;
		int32 generatorDecrementShoot = 0;
		int32 smartbombs = 0;
	} _player;

	Common::Error runScript(const ActionPackResources &resources, ActionPackVM &vm, ActionPackLevel *level);
	Common::Error playLevel(const ActionPackResources &resources, ActionPackVM &vm, const Common::String &name, int32 &result);
	Common::Error levelLoop(const ActionPackResources &resources, ActionPackVM &vm, ActionPackLevel &level, LevelClock &clock, int32 &result);
	bool loadLegacyProgress(Common::ReadStream &stream, SavedGame &saved);
	Common::String levelCallProject(const ActionPackVM &vm) const;
	void draw(ActionPackLevel &level);
	bool setPlayerValue(const Common::String &name, int32 value);
};

} // End of namespace MysticPalace

#endif
