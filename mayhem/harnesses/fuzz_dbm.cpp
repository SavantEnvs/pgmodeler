// DatabaseModel::loadModel: the .dbm model file (XML validated against the model DTDs, then the
// construction of every object type, relationships, layers and changelog). A model that loads is
// then exported to SQL and XML through the shipped .sch templates. libcore's global model state
// is reset after each input (fuzz_model_state.h).
#include "fuzz_common.h"
#include "fuzz_model_state.h"
#include "databasemodel.h"
#include "exception.h"

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv)
{
	pgmFuzzInit(argc, argv);
	pgmModelStateSave();
	return 0;
}

static int runOne(const uint8_t *data, size_t size)
{
	QString path = pgmWriteInput(data, size, "input.dbm");
	DatabaseModel model;
	try {
		model.createSystemObjects(false);
		model.loadModel(path);
	} catch(Exception &) {
		return 0;
	}
	try {
		model.getSourceCode(SchemaParser::SqlCode);
		model.getSourceCode(SchemaParser::XmlCode);
	} catch(Exception &) {}
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	int ret = runOne(data, size); // the input's DatabaseModel is destroyed on return
	pgmModelStateRestore();
	return ret;
}
