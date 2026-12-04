# A hidden implication with an empty requirement applies to all flags.
# It changes every later closure, so it needs a session of its own.
any := NewFilter("EmptyRequirementAny");;
next := NewFilter("EmptyRequirementNext");;
has := filt -> IS_SUBSET_FLAGS(WITH_HIDDEN_IMPS_FLAGS(FLAGS_FILTER(IsGroup)),
                               FLAGS_FILTER(filt));;
has(any);
TRUES_FLAGS(FLAGS_FILTER(IsObject));
InstallHiddenTrueMethod(any, IsObject);
CLEAR_HIDDEN_IMP_CACHE(IsObject);
has(any);
IS_SUBSET_FLAGS(WITH_HIDDEN_IMPS_FLAGS(FLAGS_FILTER(IsObject)), FLAGS_FILTER(any));
# an implication found that way triggers further ones
InstallHiddenTrueMethod(next, any);
CLEAR_HIDDEN_IMP_CACHE(any);
has(next);
