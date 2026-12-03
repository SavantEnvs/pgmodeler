// CsvParser::parseBuffer: CSV value/row extraction with quoting and header handling.
// Byte 0 selects the header mode; when its bit 1 is set, bytes 1..3 are the separator,
// text delimiter and line break characters (CsvParser::setSpecialChars).
#include "fuzz_common.h"
#include "csvparser.h"
#include "csvdocument.h"
#include "exception.h"

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) { pgmFuzzInit(argc, argv); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	if(size < 1) return -1;
	CsvParser parser;
	uint8_t mode = data[0];
	data++; size--;
	parser.setColumnInFirstRow(mode & 1);
	if(mode & 2) {
		if(size < 3) return -1;
		parser.setSpecialChars(QChar(data[0]), QChar(data[1]), QChar(data[2]));
		data += 3; size -= 3;
	}

	try {
		CsvDocument doc = parser.parseBuffer(QString::fromUtf8(reinterpret_cast<const char *>(data), size));
		volatile qsizetype total = 0;
		doc.getColumnNames();
		for(int r = 0; r < doc.getRowCount(); r++)
			for(int c = 0; c < doc.getColumnCount(); c++)
				total += doc.getValue(r, c).size();
	} catch(Exception &) {}
	return 0;
}
