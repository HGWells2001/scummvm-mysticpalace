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

#include "base/plugins.h"
#include "engines/advancedDetector.h"
#include "mysticpalace/mysticpalace.h"

namespace MysticPalace {

class MetaEngine final : public AdvancedMetaEngine<ADGameDescription> {
public:
	const char *getName() const override { return "mysticpalace"; }

	bool hasFeature(MetaEngineFeature feature) const override {
		return feature == kSupportsLoadingDuringStartup || checkExtendedSaves(feature);
	}

	Common::Error createInstance(OSystem *system, Engine **engine, const ADGameDescription *) const override {
		*engine = new MysticPalaceEngine(system);
		return Common::kNoError;
	}
};

} // End of namespace MysticPalace

#if PLUGIN_ENABLED_DYNAMIC(MYSTICPALACE)
REGISTER_PLUGIN_DYNAMIC(MYSTICPALACE, PLUGIN_TYPE_ENGINE, MysticPalace::MetaEngine);
#else
REGISTER_PLUGIN_STATIC(MYSTICPALACE, PLUGIN_TYPE_ENGINE, MysticPalace::MetaEngine);
#endif