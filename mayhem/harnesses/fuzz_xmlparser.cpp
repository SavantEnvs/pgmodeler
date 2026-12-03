// XmlParser::loadXMLBuffer (no DTD) followed by a full walk of the element tree.
#include "fuzz_common.h"
#include "xmlparser.h"
#include "exception.h"

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) { pgmFuzzInit(argc, argv); return 0; }

static void walk(XmlParser &p, int depth)
{
	if(depth > 64) return;
	do {
		attribs_map attrs;
		p.getElementAttributes(attrs);
		p.getElementName();
		if(p.hasElement(XmlParser::ChildElement, XML_TEXT_NODE) ||
			 p.hasElement(XmlParser::ChildElement, XML_CDATA_SECTION_NODE))
			p.getElementContent();
		if(p.hasElement(XmlParser::ChildElement, XML_ELEMENT_NODE)) {
			p.savePosition();
			if(p.accessElement(XmlParser::ChildElement))
				walk(p, depth + 1);
			p.restorePosition();
		}
	} while(p.accessElement(XmlParser::NextElement));
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	XmlParser parser;
	try {
		parser.loadXMLBuffer(QString::fromUtf8(reinterpret_cast<const char *>(data), size));
		walk(parser, 0);
	} catch(Exception &) {}
	return 0;
}
