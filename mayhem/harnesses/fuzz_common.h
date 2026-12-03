// Shared setup for the pgModeler fuzz harnesses (mayhem/harnesses/*.cpp).
#ifndef PGM_FUZZ_COMMON_H
#define PGM_FUZZ_COMMON_H

#include "application.h"
#include <QByteArray>
#include <QString>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <unistd.h>
#include <string>
#include "globalattributes.h"

// One pgModeler Application (libutils' QApplication subclass, as the CLI and GUI use) for the
// process, created once and never modified per input: the libraries downcast qApp to it, so a plain
// QCoreApplication is undefined behavior there. It runs on Qt's headless "offscreen" platform. The schema files (DTDs, .sch templates) are read-only assets found via
// PGMODELER_SCHEMAS_PATH, defaulting to the image's /mayhem/assets/schemas.
static inline void pgmFuzzInit(int *argc, char ***argv)
{
	static Application *app = nullptr;
	if(app) return;
	setenv("PGMODELER_SCHEMAS_PATH", PGM_FUZZ_SCHEMAS_DIR, 0);
	setenv("QT_QPA_PLATFORM", "offscreen", 0);
	app = new Application(*argc, *argv);
	GlobalAttributes::init(QString(PGM_FUZZ_SCHEMAS_DIR) + "/..", false);
}

// A private scratch directory under $TMPDIR (or /tmp), created once: loadModel()/loadObjectsMetadata()
// only take file names, and a segmented model may name sibling files, so inputs live alone in it.
static inline std::string pgmScratchDir()
{
	static std::string dir;
	if(!dir.empty()) return dir;
	const char *tmp = getenv("TMPDIR");
	std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/pgmfuzz.XXXXXX";
	std::string buf = tmpl;
	if(!mkdtemp(&buf[0])) abort();
	dir = buf;
	return dir;
}

// Writes the input to <scratch>/<name> (overwritten on every input) and returns its path.
static inline QString pgmWriteInput(const uint8_t *data, size_t size, const char *name)
{
	std::string path = pgmScratchDir() + "/" + name;
	FILE *f = fopen(path.c_str(), "wb");
	if(!f) abort();
	if(size && fwrite(data, 1, size, f) != size) abort();
	fclose(f);
	return QString::fromStdString(path);
}

#endif
