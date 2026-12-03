// DatabaseModel::loadObjectsMetadata: the .omf objects-metadata file (positions, colors, tags,
// textboxes, generic SQL, layers) applied to a model. Each input gets a freshly loaded copy of the
// bundled demo model (assets/samples/demo.dbm, read-only); libcore's global model state is reset
// after each input (fuzz_model_state.h).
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
	QString path = pgmWriteInput(data, size, "input.omf");
	DatabaseModel model;
	try {
		model.createSystemObjects(false);
		model.loadModel(QString(PGM_FUZZ_SCHEMAS_DIR) + "/../samples/demo.dbm");
	} catch(Exception &) {
		abort(); // the bundled sample must load
	}
	try {
		model.loadObjectsMetadata(path);
	} catch(Exception &) {}
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	int ret = runOne(data, size); // the input's DatabaseModel is destroyed on return
	pgmModelStateRestore();
	return ret;
}
