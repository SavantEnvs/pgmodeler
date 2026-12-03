// SchemaParser: pgModeler's .sch template language (%set/%unset/%if/%else, {attribs}, [plain text],
// meta/escaped chars). Input is a template buffer evaluated against a fixed attribute map.
#include "fuzz_common.h"
#include "schemaparser.h"
#include "exception.h"

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) { pgmFuzzInit(argc, argv); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	SchemaParser parser;
	// @include resolves against the search path: point it at the empty scratch dir.
	parser.setSearchPath(QString::fromStdString(pgmScratchDir()));
	parser.ignoreUnkownAttributes(true);
	parser.ignoreEmptyAttributes(true);
	QString buf = QString::fromUtf8(reinterpret_cast<const char *>(data), size);

	try {
		parser.loadBuffer(buf);
		parser.extractAttributes();
	} catch(Exception &) {}

	try {
		attribs_map attribs = {{"a", "1"}, {"b", ""}, {"name", "foo"}, {"sql-object", "TABLE"},
													 {"pgsql-ver", "17.0"}, {"list", "x,y,z"}};
		parser.loadBuffer(buf);
		parser.getSourceCode(attribs);
	} catch(Exception &) {}
	return 0;
}
