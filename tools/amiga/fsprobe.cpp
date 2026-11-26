// AmiWargus: which std::filesystem operations work on AmigaOS paths (gcc 16.2 AmigaDev, libnix).
// Every step is printed and flushed BEFORE it runs, so the last line shows what hung.
// Run in WinUAE first: the first version of this test hung a real Amiga.
// Usage: fsprobe [first step] [last step]
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

static int first = 1, last = 99, step = 0;

static bool Step(const char *what)
{
	++step;
	if (step < first || step > last) {
		return false;
	}
	printf("%2d %s ... ", step, what);
	fflush(stdout);
	return true;
}

static void Ok(const std::string &result)
{
	printf("ok [%s]\n", result.c_str());
	fflush(stdout);
}

int main(int argc, char **argv)
{
	if (argc > 1) first = atoi(argv[1]);
	if (argc > 2) last = atoi(argv[2]);
	std::error_code ec;

	if (Step("path(\"data/scripts\").string()")) Ok(fs::path("data/scripts").string());
	if (Step("path(\"RAM:amiw\") / \"a\"")) Ok((fs::path("RAM:amiw") / "a").string());
	if (Step("path(\"PROGDIR:data\") / \"scripts\"")) Ok((fs::path("PROGDIR:data") / "scripts").string());
	if (Step("parent_path, filename, extension of RAM:amiw/a/file.lua")) {
		fs::path p("RAM:amiw/a/file.lua");
		Ok(p.parent_path().string() + " | " + p.filename().string() + " | " + p.extension().string());
	}
	if (Step("lexically_normal of RAM:amiw/a/../b")) Ok(fs::path("RAM:amiw/a/../b").lexically_normal().string());
	if (Step("is_absolute RAM:amiw, is_relative data")) {
		Ok(std::string(fs::path("RAM:amiw").is_absolute() ? "abs" : "rel") + " "
		   + (fs::path("data").is_relative() ? "rel" : "abs"));
	}
	if (Step("exists(\"RAM:\", ec)")) Ok(fs::exists("RAM:", ec) ? "yes" : "no: " + ec.message());
	if (Step("exists(\"RAM:nothing-here\", ec)")) Ok(fs::exists("RAM:nothing-here", ec) ? "yes" : "no: " + ec.message());
	if (Step("exists(\"nothing-here\", ec) (relative)")) Ok(fs::exists("nothing-here", ec) ? "yes" : "no: " + ec.message());
	if (Step("is_directory(\"RAM:\", ec)")) Ok(fs::is_directory("RAM:", ec) ? "yes" : "no: " + ec.message());
	if (Step("exists(\"PROGDIR:\", ec)")) Ok(fs::exists("PROGDIR:", ec) ? "yes" : "no: " + ec.message());
	if (Step("exists(\"PROGDIR:data/scripts\", ec)")) Ok(fs::exists("PROGDIR:data/scripts", ec) ? "yes" : "no: " + ec.message());
	if (Step("create_directory(\"RAM:amiw\", ec)")) Ok(fs::create_directory("RAM:amiw", ec) ? "made" : "not made: " + ec.message());
	if (Step("create_directories(\"RAM:amiw/a/b\", ec)")) Ok(fs::create_directories("RAM:amiw/a/b", ec) ? "made" : "not made: " + ec.message());
	if (Step("fopen + file_size(\"RAM:amiw/a/f.txt\", ec)")) {
		FILE *f = fopen("RAM:amiw/a/f.txt", "w");
		if (f) { fputs("12345", f); fclose(f); }
		const auto n = fs::file_size("RAM:amiw/a/f.txt", ec);
		Ok(ec ? "error: " + ec.message() : std::to_string((unsigned long)n));
	}
	if (Step("directory_iterator(\"RAM:amiw/a\", ec)")) {
		std::string names;
		for (fs::directory_iterator it("RAM:amiw/a", ec), end; !ec && it != end; it.increment(ec)) {
			names += it->path().string() + (it->is_directory(ec) ? "/ " : " ");
		}
		Ok(ec ? "error: " + ec.message() : names);
	}
	if (Step("last_write_time(\"RAM:amiw/a/f.txt\", ec)")) {
		fs::last_write_time("RAM:amiw/a/f.txt", ec);
		Ok(ec ? "error: " + ec.message() : "read");
	}
	if (Step("remove(\"RAM:amiw/a/f.txt\", ec)")) Ok(fs::remove("RAM:amiw/a/f.txt", ec) ? "removed" : "not removed: " + ec.message());
	if (Step("remove_all(\"RAM:amiw\", ec)")) {
		const auto n = fs::remove_all("RAM:amiw", ec);
		Ok(ec ? "error: " + ec.message() : std::to_string((unsigned long)n));
	}
	if (Step("current_path(ec)")) { const fs::path p = fs::current_path(ec); Ok(ec ? "error: " + ec.message() : p.string()); }
	if (Step("absolute(\"data\", ec)")) { const fs::path p = fs::absolute("data", ec); Ok(ec ? "error: " + ec.message() : p.string()); }
	if (Step("temp_directory_path(ec)")) { const fs::path p = fs::temp_directory_path(ec); Ok(ec ? "error: " + ec.message() : p.string()); }
	if (Step("exists(\"PROGDIR:data\") without error_code (the first test did this)")) {
		Ok(fs::exists(fs::path("PROGDIR:data") / "scripts") ? "yes" : "no");
	}
	printf("end\n");
	return 0;
}
