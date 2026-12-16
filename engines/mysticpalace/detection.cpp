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

namespace MysticPalace {

static const PlainGameDescriptor games[] = {
	{"mysticpalace", "Mystic Palace"},
	{nullptr, nullptr}
};

static const ADGameDescription descriptions[] = {
	{
		"mysticpalace",
		"ActionPack runtime support is under development",
		AD_ENTRY2s("mystery.ged", "901f6411993826d7fc836617aa5dc20e", 1112,
		           "mystery/data/actionpack.api", "d4acab8e2e75a0b1313f124a93f4ab9b", 2355124),
		Common::UNK_LANG,
		Common::kPlatformWindows,
		ADGF_UNSUPPORTED,
		GUIO0()
	},
	AD_TABLE_END_MARKER
};

static const char *const directoryGlobs[] = {"mystery", "data", nullptr};

class MetaEngineDetection final : public AdvancedMetaEngineDetection<ADGameDescription> {
public:
	MetaEngineDetection() : AdvancedMetaEngineDetection(descriptions, games) {
		_maxScanDepth = 3;
		_directoryGlobs = directoryGlobs;
		_flags = kADFlagMatchFullPaths;
	}

	const char *getName() const override { return "mysticpalace"; }
	const char *getEngineName() const override { return "Mystic Palace (ActionPack)"; }
	const char *getOriginalCopyright() const override { return "ActionPack (C) FRB Computersysteme"; }

protected:
	ADDetectedGames detectGame(const Common::FSNode &parent, const FileMap &files,
	                          Common::Language language, Common::Platform platform,
	                          const Common::String &extra, uint32 skipFlags, bool) override {
		return AdvancedMetaEngineDetection::detectGame(parent, files, language, platform, extra, skipFlags, true);
	}
};

} // End of namespace MysticPalace

REGISTER_PLUGIN_STATIC(MYSTICPALACE_DETECTION, PLUGIN_TYPE_ENGINE_DETECTION, MysticPalace::MetaEngineDetection);