// Path of Building launcher for macOS (counterpart of the Windows frontend
// executable): locates Launch.lua and the Lua search paths, then hands off to
// SimpleGraphic's RunLuaFileAsWin.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mach-o/dyld.h>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

extern "C" int RunLuaFileAsWin(int argc, char** argv);

static bool ExecutableDir(fs::path& out)
{
	uint32_t size = 0;
	_NSGetExecutablePath(nullptr, &size);
	std::vector<char> buf(size + 1);
	if (_NSGetExecutablePath(buf.data(), &size) != 0) {
		return false;
	}
	std::error_code ec;
	auto exe = fs::weakly_canonical(fs::path(buf.data()), ec);
	if (ec) {
		return false;
	}
	out = exe.parent_path();
	return true;
}

static bool IsFile(fs::path const& p)
{
	std::error_code ec;
	return fs::is_regular_file(p, ec);
}

// Resolve the entry script and the number of leading arguments it consumes. An
// explicit argument may name Launch.lua itself or the directory containing it;
// anything else (e.g. the -psn_... argument Finder may pass to bundled apps) is
// forwarded to the script. Without a script argument, look for one shipped next
// to the executable (Contents/Resources/src in an app bundle, or ./src).
static fs::path FindScript(fs::path const& exeDir, int argc, char** argv, int& consumed)
{
	consumed = 0;
	if (argc > 1) {
		fs::path arg = argv[1];
		if (IsFile(arg)) {
			consumed = 1;
			return arg;
		}
		if (IsFile(arg / "Launch.lua")) {
			consumed = 1;
			return arg / "Launch.lua";
		}
	}
	for (auto const& dir : { exeDir / ".." / "Resources" / "src", exeDir / "src" }) {
		if (IsFile(dir / "Launch.lua")) {
			return dir / "Launch.lua";
		}
	}
	return {};
}

int main(int argc, char** argv)
{
	fs::path exeDir;
	if (!ExecutableDir(exeDir)) {
		fprintf(stderr, "pob: cannot determine the executable's location\n");
		return 1;
	}
	int consumed = 0;
	auto script = FindScript(exeDir, argc, argv, consumed);
	if (script.empty() || !IsFile(script)) {
		fprintf(stderr, "pob: Launch.lua not found; usage: pob <path to Launch.lua or its directory> [args]\n");
		return 1;
	}
	// The host resolves a relative script path against its own directory, so
	// hand it an absolute one.
	std::error_code ec;
	script = fs::canonical(script, ec);
	if (ec) {
		fprintf(stderr, "pob: cannot resolve '%s': %s\n", script.string().c_str(), ec.message().c_str());
		return 1;
	}

	// Windows finds the pure-Lua libraries in lua/ next to the executable
	// (runtime/lua in a PoB checkout, whose scripts live in ../src); the
	// default macOS search paths have no such entry. C modules sit next to
	// the executable. Both are read from the environment by every Lua state,
	// including those of LaunchSubScript. They are set explicitly (no ";;"
	// default path) so that neither an inherited LUA_PATH nor stray system
	// module directories take part.
	std::string luaPath = "./?.lua;./?/init.lua";
	std::string luaCPath = (exeDir / "?.so").string();
	for (auto const& candidate : { exeDir / "lua", script.parent_path() / ".." / "runtime" / "lua" }) {
		if (fs::is_directory(candidate, ec)) {
			auto dir = candidate.lexically_normal();
			luaPath += ";" + (dir / "?.lua").string() + ";" + (dir / "?" / "init.lua").string();
			break;
		}
	}
	setenv("LUA_PATH", luaPath.c_str(), 1);
	setenv("LUA_CPATH", luaCPath.c_str(), 1);

	std::string scriptStr = script.string();
	std::vector<char*> args;
	args.push_back(scriptStr.data());
	for (int i = 1 + consumed; i < argc; i++) {
		args.push_back(argv[i]);
	}
	return RunLuaFileAsWin((int)args.size(), args.data());
}
