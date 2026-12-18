# Vector and matrix objects: design notes

Where GAP's matrix and vector objects are headed, and how they will
differ from matrices that are lists of lists. This file is edited in
pull requests together with the work, so that changes to the design are
discussed and recorded in one place. The manual chapter "Vector and
Matrix Objects" (`doc/ref/matobj.xml`) states the same design for users.
Background: #6693.

**Terms.** A *list matrix* is a matrix in `IsMatrix`, a list of row
lists: plain lists, or the compressed GF(2) and 8-bit representations. A
*matrix object* is an object in `IsMatrixObj`: `IsPlistMatrixRep`,
`IsGenericMatrixRep`, `IsZmodnZMatrixRep`, cvec's matrices, ... Likewise
*list vector* (`IsRowVector`) and *vector object* (`IsVectorObj`).
`IsMatrixOrMatrixObj` is the union.

## Central changes

1. **The two kinds are disjoint.** No object is both a list matrix and a
   matrix object. Today compressed matrices and vectors are both; they
   become list matrices and list vectors only. cvec's matrices and
   vectors are both too and must become one or the other.
2. **The two kinds do not mix.** Arithmetic and comparison between the
   kinds is an error: `v * M`, `M * v`, `M + L`, `M = L`. Today a plain
   list times a matrix object silently returns a list of matrices,
   because matrix objects count as scalars. Conversion is explicit:
   `Matrix( L, M )`, `Unpack( M )`.
3. **One API for both kinds.** Every operation documented for matrix
   objects also works for list matrices (`NumberRows`, `M[i,j]`,
   `RowOfMatrix`, `ExtractSubMatrix`, `ZeroVector( n, M )`, ...). Code
   written against this API serves both kinds, as long as each call gets
   one kind. List matrices keep the list API on top.
4. **A matrix object's base domain and representation are fixed.** Both
   are set at creation, entries lie in the base domain, and operations
   return results with the input's representation and base domain.
   Changing either is explicit: `Matrix( A, B )` gives the entries of `A`
   in the representation and over the base domain of `B`;
   `ChangedBaseDomain( M, R )` and `Matrix( filt, R, M )` cover the cases
   without an example object.
5. **Equality is strict.** Two matrix objects are equal only with the
   same representation (`ConstructingFilter`), equal base domains
   (compared with `=`) and equal entries. Comparing (`=`, `<`) matrix
   objects with different representations or base domains is an error,
   not `false`: such a comparison almost always means a bug in the
   calling code. Hence `in`, `Position` and `Set` raise errors on lists
   that mix them. List matrices keep comparing entries only.
6. **Arithmetic needs matching operands.** Sums and products of matrix
   and vector objects need the same representation and equal base
   domains; otherwise they raise an error. Converting is one call: for a
   GF(2) matrix `A` and a GF(4) matrix `B`, `Matrix( A, B )` is `A` over
   GF(4) in `B`'s representation, and `Matrix( B, A )` is `B` over GF(2)
   in `A`'s, with an error if an entry of `B` is not in GF(2). Relaxing
   this rule later (GF(2) times GF(4) gives GF(4)) stays possible;
   tightening it later would break code.
7. **New objects are built from an example object.** `Matrix( list, M )`,
   `ZeroMatrix( m, n, M )`, `Vector( list, M )`, `ZeroVector( n, M )`,
   `RowOfMatrix( M, i )` give objects that fit `M`. Library code never
   picks a representation itself. Only entry points without an example
   object (`GL( n, F )`, `IdentityMatrix( F, n )`, `F^n`) choose a
   default for `F`, and they delegate to a variant that takes the
   representation as an argument. The defaults for matrices and vectors
   fit together, so `OrbitsDomain( GL( n, F ), F^n )` keeps working.
   Today `Sp` has such a variant, `GL` and `SL` have only the option
   `ConstructingFilter`, and `FullRowSpace` has neither.
8. **Rows are read and changed through operations, not `M[i]`.** Code
   using `M[i]` expects the row itself: `M[i][j]:= x` must change `M`
   just as `M[i,j]:= x` does. Supporting that in every representation
   would be costly, so `M[i]` exists only for list matrices and
   `IsRowListMatrix`. For every matrix, `RowOfMatrix( M, i )` returns a
   copy of a row, the row and column operations (`AddMatrixRows`,
   `MultMatrixRow`, `SwapMatrixRows`, ...) change `M` in place, and
   `M[i,j]` accesses single entries. Library algorithms (echelon forms,
   nullspaces, solving, the MeatAxe) use only these.
9. **A small required core per representation.** A representation
   implements entries, dimensions, `BaseDomain`, `ConstructingFilter`,
   `Unpack`, the `New*` constructors and arithmetic. Everything else has
   generic methods in the library, which a representation may override
   for speed. The test suite runs every operation over every
   representation, list matrices included.

## Additions to the interface

- **Stacking matrices** vertically and horizontally, for both kinds; all
  operands of one kind, representation and base domain. A grid of
  blocks is a vertical stack of horizontal ones. The library stacks
  matrices at about 60 sites vertically and 30 horizontally (for
  instance `SumIntersectionMat` builds `[ [ M1, M1 ], [ M2, 0 ] ]`);
  packages at about 45 sites that can see matrix objects (recog, nofoma,
  FinInG, cvec). Block-diagonal `DirectSumMat` and `KroneckerProduct`
  already accept matrix objects; `DirectSumMat` gets documented.
- **No operations that add or remove rows or columns.** A matrix
  object's dimensions are fixed. 9 sites add rows in place to a matrix
  that may be a matrix object (cvec 4, recog 3, matgrp 1,
  `lib/meatauto.gi` 1); each can stack instead, and removing is
  `ExtractSubMatrix`.
- **Entry loops are evidence.** Code that reads or writes every entry
  of a row, column or matrix with `M[i,j]` is slower than it needs to
  be, and often works around a missing operation; setting single
  entries, as for an elementary matrix, is fine. When we port library
  and package code, each such loop is replaced by an existing operation
  or becomes the case for a new one. The manual says this to users in a
  section on using matrix objects efficiently.

  A first scan found 306 entry loops that can see matrix objects, in the
  affected packages and the library. 61 can use an existing operation
  (mostly `PositionNonZeroInRow`, row and column operations,
  `DiagonalOfMatrix`), 182 are fine (single entries, pivot reads,
  conversions between base domains such as reduction modulo d or
  lifting from Z/mZ to the integers, which touch every entry by
  nature), and 63 need an operation that does not exist yet. Candidates, with the
  number of sites each would serve (names to be decided):
  - **Frobenius**: every entry raised to the power q = p^e, p the
    characteristic: 19 sites (forms 9, FinInG 6, recog 3,
    ClassicalMaximals 1), several of them `M ^ frob` methods that
    forms and FinInG install themselves. No general "apply a function
    to every entry": that is still entrywise. Each representation
    implements Frobenius as suits its storage; for entries stored as
    coefficient vectors over GF(p), one GF(p)-linear map applied to the
    whole matrix beats powering each entry, and the base domain can
    cache that map. It also tests whether all entries lie in a
    subfield GF(p^d): `M` is fixed by the Frobenius for q = p^d.
  - **Entries in a subfield**: 6 sites (FinInG 5, forms 1) test
    whether a matrix can be written over a subfield (subgeometries,
    intertwiners); see Frobenius. 3 further sites compute the field of
    the entries only to know what to work over, which `BaseDomain`
    answers for matrix objects; only `FieldOfMatrixList` needs the
    smallest field.
  - **First nonzero entry in a column**, below a given row: 9 sites.
    Pivot searches of elimination by columns (`DeterminantMatDestructive`,
    `TRIANGULIZE_MAT_GENERIC`, the MeatAxe's basis reduction, recog 2)
    and zero-column tests (utils 3). The library sites could instead
    pivot by rows, as `SemiEchelonMat` does.
  - **Scalar-matrix test**, `IsScalarMatrix`: 5 sites plus 5 calls of
    recog's `RECOG.IsScalarMat`. homalg declares a property of that
    name for its own matrices.
  - **Upper or lower triangular part** (quadratic from bilinear
    forms): 9; the inverse of `BlownUpMat`: 3; `NumberFFVector` for
    vector objects: 3.
  - A column as a vector, a row set from a vector, a multiple of a
    vector or of another matrix's row added to a row: 1 or 2 each,
    but the generic `AddMatrix` needs the last one.

## List matrices and matrix objects compared

| | list matrix | matrix object |
|---|---|---|
| is a list | yes: `Length`, `M[i]`, `Add`, `for r in M` | no; `M[i]` only in `IsRowListMatrix` |
| base domain | not stored; derived from the entries | stored, fixed at creation |
| entries | any ring elements, fields may mix | in the base domain |
| representation | may change: assigning `Z(7)` into a GF(2) vector makes it a plain list | fixed |
| dimensions | a matrix with no rows has no column count | stored, any m×n including 0 |
| `A = B` | entries only: the identities over GF(2) and GF(4) are equal | same representation, equal base domains, equal entries; other representation or base domain: error |
| `A < B` | lexicographic, any two | lexicographic; other representation or base domain: error |
| hash | must normalise (GF(2) vs GF(4)) | each representation hashes as it likes, consistent with `=` |
| with the other kind | error | error |
| `A * B`, `A + B` with another representation or base domain | GF(2) times GF(4) gives GF(4) | error; convert with `Matrix( A, B )` |
| scalar outside the base domain, e.g. `Z(4) * M` over GF(2) | result over GF(4) | error (open) |
| results of library functions | list matrices, compressed where possible | input's representation and base domain |
| vectors it acts on | list vectors | vector objects from `ZeroVector( n, M )` etc. |

Strict equality is what makes per-representation hashing possible: with
entry-only equality, a GF(2) and a GF(4) identity must hash alike, so
every hash has to normalise first.

## Consequences

- **Default representations.** Over GF(q) with q ≤ 256, constructors
  without a filter (`Matrix( GF(4), list )`, `IdentityMatrix( GF(4), n )`)
  still return compressed list matrices. The default moves to matrix
  objects in one later step, together with the packed representations
  (separate effort).
- **Matrix groups.** A matrix group `G` answers `BaseDomain( G )`,
  `ConstructingFilter( G )` and `CompatibleVectorFilter( G )` as its
  identity `One( G )` does; whether the values are stored is to be
  determined. `NaturalModule( G )` is the full row space over
  `BaseDomain( G )` of the vectors that fit `G`. `Orbits( G )` and
  `OrbitsDomain( G )`, an error today, act on `NaturalModule( G )` by
  default; if that is infinite, they raise an error that says so.
  The number of rows of the matrices is the degree of `G`:
  `DegreeOfMatrixGroup( G )` or `Degree( G )`, as in irredsol, because
  the dimension of a matrix group means something else, for example for
  Lie groups. `DimensionOfMatrixGroup`, used by 21 packages, stays as a
  synonym.
- **Library.** The MeatAxe answers in the module's representation.
  Natural modules, orbits and nice monomorphisms use vector objects
  compatible with the group's matrices. `CompatibleVector` and
  `PositionLastNonZero` are deprecated.
- **Packages.** About a dozen packages change; see the next section.

## Packages

From reading the current package versions; not yet confirmed by runs.
*Must*: the package's own tests fail at the switch. *Should*: it fails
only when users pass matrix objects.

- **cvec** (must). Its matrices and vectors are lists and objects at
  once and must become one or the other. `NewMatrix` must accept
  compressed rows (1 line; this alone causes 146 diffs in FinInG). The
  echelon operations and `CleanRow` are declared for `IsRowListMatrix`
  and `IsVectorObj` and must cover both kinds (~40 lines).
- **FinInG** (must, through cvec). Nothing beyond cvec's fix while cvec
  objects are lists. If they stop being lists: 8 places multiply cvecs
  with list matrices (base changes from forms) and ~15 use cvec
  matrices as lists; convert once with `NewMatrix( IsCMatRep, ... )`
  or `Unpack`.
- **semigroups** (must). Finite-field matrix semigroups are recognised
  by `IsMatrixObj` (~20 sites), so compressed matrices drop out; use
  `IsMatrixOrMatrixObj` (~25 lines). Should: results built with
  `Matrix( list, M )` instead of the default representation, no
  `mat[i]` on matrix objects (~12 lines).
- **recog** (should; ~70 sites, the most). MeatAxe bases are converted
  with `ConvertToMatrixRep` and multiplied with group elements; orbits
  start from `One( g )[1]`. Use `Matrix( B, g )`, `ZeroVector( d, g )`,
  `StandardBasisVector`. Most of the base changes disappear once the
  MeatAxe answers in the module's representation.
- **forms** (should; 22 sites). Gram matrices are stored as lists and
  multiplied with group elements in `GO`, `GU`, `SU`, `CO` with a form
  and `PreservedForms`. Convert once with `Matrix( gram, g )`, as the
  `Sp` code already does.
- **orb** (should). No hash function for vector or matrix objects
  (~30 lines, or GAP's per-representation hash); 5 row accesses.
- **genss** (should; 9 sites). `ZeroMutable( gens[1][1] )` and rows of
  identity matrices; use `ZeroVector( d, g )`, `RowOfMatrix`.
- **nofoma** (should; ~13 sites). Rows of identity matrices and
  results, 2 `CompatibleVector`, a `ZeroMatrix` in the default
  representation. Becomes must if `Matrix( Rationals, list )` stops
  returning matrices with rows.
- **matgrp** (should; 8 sites). List bases and vectors times group
  elements; `List( M, r -> List( r, Int ) )` on matrix objects. Use
  `Matrix( B, g )`, `Vector( v, g )`, `Unpack`.
- **utils** (should; 8 sites). Rows of `ExtractSubMatrix` and
  `MutableCopyMatrix` results; use `ExtractSubMatrix` or `M[i,j]`.
- **classicalmaximals** (should; 2 sites, only over large fields).
  Plist matrix objects mixed with list matrices.
- **atlasrep** (should; 2 lines). `Length( M )` and `M[1]` in
  `MeatAxeString`; use `NumberRows`, `NumberColumns`.
- **homalg** and its family: no change. Its matrices are in
  `IsMatrixObj` without `BaseDomain` or `ConstructingFilter` (see open
  questions).

## How we get there

1. Agree on these notes.
2. Rewrite the manual chapter "Vector and Matrix Objects" (drafted):
   the rules and the table above, how to write code that serves both
   kinds, every interface section with examples, the required core for
   implementors.
3. Write the complete code on one branch: the library, and ports of the
   affected packages, as far as possible. Porting real code shows what
   the interface still lacks; gaps go back into these notes and the manual.
4. Agree with the package maintainers on their changes. Where a change
   works with both the old and the new GAP, the package releases it
   first; GAP switches once all affected packages have.
5. Split the branch into PRs for review.

## Alternative not taken

Leave `IsMatrixObj` and `IsVectorObj` as they are and add a third kind
beside them (say `IsMatObj`, `IsVecObj`) with the rules above. It would
spare packages a switch, but only for a while: GAP would document and
maintain two overlapping interfaces and remove the old one later anyway,
forcing the same switch. We change `IsMatrixObj` itself and switch the
affected packages together with GAP.

## Open questions

- Names for stacking. Proposal: `VerticalJoin` and `HorizontalJoin`,
  as in Magma; no GAP package declares them. (homalg's `UnionOfRows` and
  `UnionOfColumns` are not used.)
- Objects in `IsMatrixObj` that do not provide the required core
  (homalg matrices): do they implement it, or leave `IsMatrixObj`?
- Scalars and entries outside the base domain.
- `ChangedBaseDomain( M, R )` when `M`'s representation does not support
  `R`: fall back to another representation of the same kind, or error?
- `M in G` for a matrix group `G` in another representation.
- How matrix objects print.

## Status (December 2026)

The split of compressed matrices and vectors out of `IsMatrixObj` and
`IsVectorObj` exists as a branch (`mh-ai/compressed-not-matobj-v2`),
tested against the package distribution. Merged: `Trace` (#6883),
objects with memory (#6919). Bug fixes open: ZnZ (#6886), plist vector
times matrix object (#6932). On hold until this design is agreed:
`Vector( list, M )` and `RowOfMatrix` (#6884), `CompatibleVectorFilter`
never `fail` (#6933).
