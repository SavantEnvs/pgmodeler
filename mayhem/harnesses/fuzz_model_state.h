// Per-input reset of libcore's process-global model state, for the harnesses that build a
// DatabaseModel (fuzz_dbm, fuzz_omf).
//
// Loading a model leaves state behind in statics that a destroyed DatabaseModel never undoes:
//  - PgSqlType::user_types: every table/view/sequence/domain/type the model declares is pushed
//    here (PgSqlType::addUserType); ~DatabaseModel only marks its entries "__invalidated_type__"
//    (PgSqlType::invalidateUserTypes) and never erases them, so the vector, and the indices that
//    PgSqlType stores into it, would grow with every input;
//  - the object id counters (BaseObject::global_id and the per-class Role/Tablespace/DatabaseModel/
//    Schema/Tag counters), which number objects in creation order and so decide the order of the
//    generated code.
// They are private statics with no reset API, so the harness reaches them through the
// explicit-instantiation access rule ([temp.explicit]: access is not checked on the template
// arguments of an explicit instantiation) instead of patching upstream. pgmModelStateSave() records
// them after LLVMFuzzerInitialize; pgmModelStateRestore() puts them back after each input, once that
// input's DatabaseModel is destroyed: no object of that input is alive then, so nothing still holds
// an index past the baseline.
#ifndef PGM_FUZZ_MODEL_STATE_H
#define PGM_FUZZ_MODEL_STATE_H

#include "pgsqltypes/pgsqltype.h"
#include "baseobject.h"
#include "databasemodel.h"
#include "role.h"
#include "schema.h"
#include "tablespace.h"
#include "tag.h"
#include <vector>

template <typename Key, typename Key::type Member>
struct PgmStaticAccess {
	friend typename Key::type pgmStatic(Key) { return Member; }
};

#define PGM_STATIC_TAG(key, mtype, member)                       \
	struct key { using type = mtype *; friend type pgmStatic(key); }; \
	template struct PgmStaticAccess<key, &member>;

PGM_STATIC_TAG(PgmUserTypes, std::vector<UserTypeConfig>, PgSqlType::user_types)
PGM_STATIC_TAG(PgmGlobalId, unsigned, BaseObject::global_id)
PGM_STATIC_TAG(PgmRoleId, unsigned, Role::role_id)
PGM_STATIC_TAG(PgmTabspaceId, unsigned, Tablespace::tabspace_id)
PGM_STATIC_TAG(PgmDbModelId, unsigned, DatabaseModel::dbmodel_id)
PGM_STATIC_TAG(PgmSchemaId, unsigned, Schema::schema_id)
PGM_STATIC_TAG(PgmTagId, unsigned, Tag::tag_id)
#undef PGM_STATIC_TAG

struct PgmModelState {
	size_t user_types;
	unsigned ids[6];
};

static inline unsigned *pgmIdCounter(int i)
{
	switch(i) {
		case 0: return pgmStatic(PgmGlobalId());
		case 1: return pgmStatic(PgmRoleId());
		case 2: return pgmStatic(PgmTabspaceId());
		case 3: return pgmStatic(PgmDbModelId());
		case 4: return pgmStatic(PgmSchemaId());
		default: return pgmStatic(PgmTagId());
	}
}

static PgmModelState pgm_model_baseline;

static inline void pgmModelStateSave()
{
	pgm_model_baseline.user_types = pgmStatic(PgmUserTypes())->size();
	for(int i = 0; i < 6; i++)
		pgm_model_baseline.ids[i] = *pgmIdCounter(i);
}

static inline void pgmModelStateRestore()
{
	std::vector<UserTypeConfig> &types = *pgmStatic(PgmUserTypes());
	if(types.size() > pgm_model_baseline.user_types)
		types.erase(types.begin() + pgm_model_baseline.user_types, types.end());
	for(int i = 0; i < 6; i++)
		*pgmIdCounter(i) = pgm_model_baseline.ids[i];
}

#endif
