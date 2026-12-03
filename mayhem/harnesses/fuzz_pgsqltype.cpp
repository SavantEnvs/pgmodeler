// PgSqlType::parseString: PostgreSQL type-name parsing (dimensions, length/precision, interval,
// timezone and PostGIS spatial modifiers), then SQL/XML code generation for the parsed type.
#include "fuzz_common.h"
#include "pgsqltypes/pgsqltype.h"
#include "exception.h"

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) { pgmFuzzInit(argc, argv); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	try {
		PgSqlType type = PgSqlType::parseString(QString::fromUtf8(reinterpret_cast<const char *>(data), size));
		type.getTypeName(true);
		*type;
		type.getSourceCode(SchemaParser::SqlCode);
		type.getSourceCode(SchemaParser::XmlCode);
	} catch(Exception &) {}
	return 0;
}
