# Vector and matrix objects: design notes

This document discusses where GAP's matrix and vector objects are
headed, and how they will differ from matrices that are lists of lists.
The manual chapter "Vector and Matrix Objects" (`doc/ref/matobj.xml`)
describes the same design from the point of view of a user.

## Motivation

Traditionally, a matrix in GAP is a list of row vectors. Such a matrix
does not know over which ring it is defined, it cannot represent all
matrices without rows or columns, and its entries have to be stored row
by row. Matrix objects were introduced to overcome this: they know their
base domain and their dimensions, and they can store their entries in
any way.

However, the two kinds of matrices are not cleanly separated. Compressed
matrices over small finite fields belong to both, so code can rely
neither on the rules for lists nor on those for matrix objects. For
example, GAP may compress a list matrix when a function merely reads it,
and thereby turn it into a matrix object. This document describes how we
want to separate the two kinds, and what follows from that.

## Terms

- A *list matrix* is a matrix in the filter `IsMatrix`, that is, a list
  of row vectors. It can be a plain list of plain lists, or one of the
  compressed matrices over GF(2) and over fields with up to 256
  elements.
- A *matrix object* is an object in the filter `IsMatrixObj`. Examples
  are matrices in `IsPlistMatrixRep`, `IsGenericMatrixRep` and
  `IsZmodnZMatrixRep`.
- Likewise, a *list vector* is a vector in `IsRowVector`, and a *vector
  object* is an object in `IsVectorObj`.
- The filter `IsMatrixOrMatrixObj` contains the matrices of both kinds,
  that is, all list matrices and all matrix objects. It does not contain
  vectors.
- A *representation* of matrix objects is one particular way to store
  them, for example `IsGenericMatrixRep`. Technically, it consists of a
  filter and of methods that implement the operations for objects in
  this filter. For a matrix object `M`, `ConstructingFilter( M )` returns
  that filter. It never changes during the lifetime of `M`. This is
  different for list matrices: GAP may compress them at any time, even
  if they are immutable (see issue #6982).

## Central changes compared to GAP 4.17

1. **The two kinds are disjoint.** No object is both a list matrix and a
   matrix object, and likewise no object is both a list vector and a
   vector object. In GAP 4.17, compressed matrices and vectors are both.
   With this plan, they become list matrices and list vectors only. The
   matrices and vectors of the cvec package are currently both as well,
   and will have to become one or the other.
2. **The two kinds do not mix.** Arithmetic and comparisons that involve
   both kinds raise an error. For example, this holds for `v * M`,
   `M * v`, `M + L` and `M = L`, if `M` is a matrix object, `L` is a list
   matrix and `v` is a list vector. It also holds for operations that
   change one of their arguments in place, such as
   `AddRowVector( v, w, c )` and `CopySubMatrix`. In GAP 4.17, the
   product of a plain list and a matrix object silently returns a list of
   matrices, because matrix objects count as scalars. To convert between
   the two kinds, use `Matrix( L, M )` or `Unpack( M )`.
3. **Both kinds share one API where this is sensible.** Whenever it makes
   sense, the operations documented for matrix objects also work for list
   matrices. Examples are `NumberRows`, `M[i,j]`, `RowOfMatrix`,
   `ExtractSubMatrix` and `ZeroVector( n, M )`. Code that only uses this
   shared API works for both kinds, as long as all arguments of each call
   are of the same kind. In addition, list matrices continue to support
   all list operations.

   There is one exception: a list matrix without rows is the empty list
   `[]`, which does not know its number of columns, and some functions do
   not accept or return it. For example, `BaseMat( [] )` raises an error.
   Hence code for both kinds has to treat this case separately. We do not
   want to change this, because any change is likely to break existing
   code. Matrix objects do not have this problem, because they store their
   dimensions.
4. **The base domain and the representation of a matrix object are
   fixed.** Both are determined when the object is created, and all
   entries lie in the base domain. Operations return results with the
   same representation and base domain as their input. If one wants to
   change either of them, one has to create a new matrix: `Matrix( A, B )`
   returns a matrix with the entries of `A`, in the representation and
   over the base domain of `B`. If there is no suitable example object
   `B`, one can use `ChangedBaseDomain( M, R )` or `Matrix( filt, R, M )`.
   Not every representation supports every base domain `R`. If the one of
   `M` does not support `R`, then `ChangedBaseDomain( M, R )` returns a
   matrix in `IsGenericMatrixRep`. For a list matrix `M`, the result is
   always a list matrix.
5. **Equality is strict.** Two matrix objects can only be compared, via
   `=` or `<`, if they have the same representation and equal base
   domains. Otherwise an error is raised, instead of returning `false`,
   because such a comparison almost always indicates a bug in the calling
   code. As a consequence, `in`, `Position` and `Set` raise errors for
   lists in which such matrices are mixed. For list matrices nothing
   changes: only their entries are compared.
6. **Arithmetic needs matching operands.** Sums and products of matrix
   objects are only defined if the operands have the same representation
   and equal base domains, and likewise sums of vector objects. A vector
   object `v` can be multiplied with a matrix object `M` if the
   representation of `v` is `CompatibleVectorFilter( M )`, and both have
   equal base domains. Otherwise an error is raised, and the user has to
   convert one of the operands first. The same rules apply to operations
   that change a vector or a matrix in place. Suppose `A` is a matrix
   over GF(2), and `B` is a matrix over GF(4). Then `Matrix( A, B )`
   turns `A` into a matrix over GF(4), in the representation of `B`.
   Conversely, `Matrix( B, A )` turns `B` into a matrix over GF(2), and
   raises an error if this is not possible because some entry of `B`
   does not lie in GF(2). We can still relax this rule later, for
   example by allowing products of matrices over GF(2) and GF(4). Making
   a relaxed rule stricter later would break code.

   Scalars have to be integers or lie in the base domain. For example,
   `Z(4) * A` raises an error for the matrix `A` over GF(2). To compute
   this product, use `Z(4) * ChangedBaseDomain( A, GF(4) )`.
7. **New objects are built from an example object.** `Matrix( list, M )`,
   `ZeroMatrix( m, n, M )`, `Vector( list, M )`, `ZeroVector( n, M )` and
   `RowOfMatrix( M, i )` return objects that fit the matrix `M`. This way,
   library code does not have to choose a representation itself.

   The results of these functions are always new, mutable objects. In
   particular, `Matrix( list, M )` copies the rows in `list`, so
   changing one of these rows later does not change the matrix. In GAP
   4.17, this depends on the representation of `M`. The result is also
   mutable if `list` is immutable; use `MakeImmutable` to get an
   immutable matrix.

   If `M` is a plain list matrix over a finite field with at most 256
   elements, then `Vector` and `ZeroVector` return compressed vectors, and
   `Matrix` and `ZeroMatrix` return matrices with compressed rows. In GAP
   4.17, only `ZeroMatrix` does this. Code that uses several of these
   functions then gets rows in different representations, which made a
   test of nofoma 19% slower.

   Functions that are not given any matrix or vector, such as
   `GL( n, F )`, `IdentityMatrix( F, n )` and `F^n`, have to choose a
   default representation that depends on `F`. For this purpose, GAP has
   the functions `DefaultMatrixRepForBaseDomain` and
   `DefaultVectorRepForBaseDomain`, which are not documented yet. So
   far, not all functions use them: if `F` has more than 256 elements,
   then `IdentityMatrix( F, n )` returns a matrix object, while the
   elements of `GL( n, F )` and `F^n` are list matrices and list
   vectors. This has to be unified, such that the defaults for matrices
   and vectors fit together, and for example
   `OrbitsDomain( GL( n, F ), F^n )` keeps working.

   For each of these functions there should also be a variant that takes
   the representation as an argument. At the moment this is only the case
   for some of them. For example, `IdentityMatrix( filt, F, n )` and
   `Sp( filt, d, q )` accept a representation such as `IsPlistMatrixRep`
   as the argument `filt`. For `GL` and `SL`, one can only specify it via
   the global option `ConstructingFilter`. `FullRowSpace` and most of the
   other functions for classical groups do not support this at all.
8. **Rows are read and changed through operations, not via `M[i]`.**
   Existing code that works with list matrices expects that, for example,
   `M[i][j]:= x` modifies `M`. Supporting this in every representation of
   matrix objects would be costly. Therefore `M[i]` is only available for
   list matrices, and for matrix objects in `IsRowListMatrix`. Instead,
   the following works for all matrices: `RowOfMatrix( M, i )` returns a
   copy of a row, row and column operations such as `AddMatrixRows`,
   `MultMatrixRow` and `SwapMatrixRows` modify `M` in place, and `M[i,j]`
   gives access to single entries.

   For now, we keep `M[i]` for matrix objects in `IsRowListMatrix`,
   because existing code uses it. We can deprecate it later, and probably
   should: as long as `M[i]` works for some matrix objects, it is hard to
   avoid using it by accident in code that is meant for all of them, at
   least until the default representation is one that does not support it.
   Until then, tests with `IsGenericMatrixRep`, which does not support
   `M[i]`, can find such code.

   The copy returned by `RowOfMatrix` is always mutable, also if `M` is
   immutable, and changing it never changes `M`. Code that changes a row
   it got from a matrix therefore needs no `ShallowCopy`. In contrast,
   `RowsOfMatrix( M )` returns an immutable list of immutable rows, which
   do not change when `M` changes. This is how `RowsOfMatrix` behaves
   already. It is meant for reading, for example as the starting points
   of orbits, which must be immutable, or for selecting rows for a new
   matrix via `Matrix( rows{ [ 1, 3 ] }, M )`.

   The algorithms in the library, for
   example for echelon forms, nullspaces and solving linear systems, will
   only use these. We will add further operations for rows, and possibly
   also for columns, as needed, based on what we see in existing code and
   on feedback by users.
9. **A representation only has to implement a small set of operations.**
   These are access to the entries, the dimensions, `BaseDomain`,
   `ConstructingFilter`, the constructors such as `NewMatrix`, and
   arithmetic. All of them are required. In particular, every matrix
   object must have a `ConstructingFilter`, because otherwise the
   library cannot create new objects that fit it. For everything else
   there are generic methods in the library. A representation can
   provide its own methods for these operations to make them faster. The
   test suite will run all operations for all representations, and also
   for list matrices.

## Additions to the interface

The following is a list of additions to the interface that we are
currently planning. Some are more detailed than others.

- **Stacking matrices.** Stacking two matrices vertically means to put
  one below the other. The result has all rows of the first matrix,
  followed by all rows of the second one, so both must have the same
  number of columns. Stacking them horizontally means to put them next to
  each other, so both must have the same number of rows. We want to add
  functions for both, which also accept more than two matrices. They will
  work for list matrices and for matrix objects, but all matrices in one
  call must have the same kind, representation and base domain.

  The library currently does this by hand in about 90 places. For
  example, `SumIntersectionMat` forms the matrix
  `[ [ M1, M1 ], [ M2, 0 ] ]`. In packages, we found about 45 places that
  may have to deal with matrix objects.

  We do not plan a separate function that forms a matrix from a grid of
  blocks, because the two functions can be combined for that: first stack
  the blocks in each row of the grid horizontally, then stack the results
  vertically. For block diagonal matrices and for Kronecker products
  there already are `DirectSumMat` and `KroneckerProduct`, which also
  accept matrix objects. So far `DirectSumMat` is not documented; we will
  change that.
- **Adding or removing rows and columns is not planned.** At the moment
  we have no plans to support operations that add rows or columns to an
  existing matrix, or remove them from it. The reason is that the
  dimensions of a matrix object are fixed. Instead, one can create a new
  matrix: via stacking in order to add rows or columns, and via
  `ExtractSubMatrix` in order to remove some. If we discover an
  application that critically needs to modify the dimensions in place, we
  can re-evaluate this.
- **Frobenius maps.** We want to add an operation that raises every entry
  of a matrix to the power q = p^e, where p is the characteristic. We
  found 19 places that do this entry by entry, in recog, forms, FinInG
  and ClassicalMaximals. A representation can often do this much faster.
  For example, if the entries are stored as coefficient vectors over
  GF(p), then the Frobenius map is linear over GF(p), and can be applied
  to the whole matrix at once. The operation can also be used to test
  whether all entries lie in the subfield GF(p^d), because this is the
  case if and only if the matrix is fixed by the map for q = p^d. FinInG
  and forms need this test.
- **Testing for scalar matrices.** A property `IsScalarMatrix` would
  replace `RECOG.IsScalarMat` and similar code in recog, genss and nofoma.
  The homalg package already declares a property with this name for its
  own matrices.
- **Echelon bases.** An echelon basis is an object that stores a basis of
  a vector space in echelon form, and grows by one vector at a time. This
  is needed for example when a vector is multiplied by the generators of a
  group again and again, in order to compute the smallest invariant
  subspace that contains it. The MeatAxe, nofoma, recog and cvec all
  contain their own code for this. We propose the following functions:
  - `EmptyEchelonBasis( F, zero )` creates an echelon basis over the field
    `F` without vectors. The zero vector `zero` determines which vectors
    can be added. It can also be a zero matrix, for spaces of matrices.
  - `ReduceByEchelonBasis( B, v )` changes `v` in place, by subtracting a
    linear combination of the vectors in `B` such that `v` becomes zero at
    the pivots of `B`. It returns the position of the first nonzero entry
    of the changed vector `v`, or `fail` if `v` is now zero. With an
    optional third argument, one also gets the coefficients of the linear
    combination.
  - `AddToEchelonBasis( B, v, pos )` adds the reduced vector `v`, whose
    first nonzero entry is at `pos`.
  - `ExtendEchelonBasis( B, v )` combines the previous two steps.
  - `VectorsOfEchelonBasis( B )`, `PivotsOfEchelonBasis( B )` and
    `HeadsOfEchelonBasis( B )` return the stored data.

  GAP already has `MutableBasis` for a similar purpose, but it provides
  neither the coefficients nor the pivots. We want to keep it, and to
  implement it on top of echelon bases for spaces of vectors and matrices.
- **The space spanned by the rows of a matrix.** We want to add an
  attribute `RowSpace( M )` that returns this space, as a subspace of the
  space of all vectors of this length over `BaseDomain( M )`. Its elements
  are list vectors if `M` is a list matrix, and otherwise vector objects
  that fit `M`. At the moment `RowSpace` is an undocumented synonym of
  `FullRowModule`. The library uses it twice, and none of the packages
  distributed with GAP does, so we can give the name a new meaning.
- **More in-place operations.** With `AddMatrix` and `MultMatrix` one can
  already add matrices and multiply them by scalars in place. We want to
  add operations that do the following with a given mutable object. For
  each of them there will be a generic method that works entry by entry,
  but many representations can do much better.
  - `SetToZero( M )` sets all entries of a matrix or vector to zero.
    Currently one can use `MultMatrix( M, 0 )` or `MultVector( v, 0 )`
    for this, as the GAP library, cvec and recog do in four places.
  - `SetToOne( M )` sets a square matrix to the identity matrix.
  - `AddMatrixProduct( Z, A, B, c )` adds the product `A * B`, multiplied
    by the optional scalar `c`, to the matrix `Z`. This is useful for sums
    of products and for multiplying matrices block by block. In order to
    store just the product in `Z`, one first sets `Z` to zero. We also
    want an operation that adds a product `v * M` to a vector. In both
    cases, it is an error if the object to be changed is also one of the
    factors, because then a temporary copy would be needed, and avoiding
    such copies is the purpose of this operation.

  The last operation can avoid allocations in inner loops that compute
  many products and need each of them only briefly. Before we add it, we
  should measure how much this helps. AbstractAlgebra, Nemo and OSCAR
  provide similar functions, called `zero!`, `one!` and `addmul!`.
- **Further candidates.** The following would each replace code in a few
  places: finding the first nonzero entry in a column, starting from a
  given row; the upper or lower triangular part of a matrix; the inverse
  of `BlownUpMat`; `NumberFFVector` for vector objects; getting a column
  as a vector; replacing a row by a given vector; and adding a multiple
  of a vector, or of a row of another matrix, to a row.

## Loops over matrix entries

Code that reads or writes every entry of a row, a column or a whole
matrix via `M[i,j]` is usually slower than necessary. Often it does by
hand what an existing operation already does, or it indicates that an
operation is missing. On the other hand, accessing single entries is
fine, for example to create an elementary matrix. The manual explains
this in a section on using matrix objects efficiently.

We use this as a guide when we adapt code in the library and in packages:
each such loop should either be replaced by an existing operation, or be
considered as an argument for adding a new one. In a first survey of the
library and of the packages listed below, we found 306 loops that may
have to deal with matrix objects. Of these, 61 can be replaced by an
existing operation, and 182 are fine as they are. The remaining 63 led to
most of the proposals in the previous section.

## List matrices and matrix objects compared

The following table shows how the two kinds will differ.

| | list matrix | matrix object |
|---|---|---|
| is a list | yes: `Length`, `M[i]`, `Add`, `for r in M` | no; `M[i]` only in `IsRowListMatrix` |
| base domain | not stored; derived from the entries | stored, fixed at creation |
| entries | any ring elements, fields may mix | in the base domain |
| representation | may change: for example, GAP may compress a plain list, and assigning `Z(7)` to an entry of a vector over GF(2) turns it into a plain list | fixed |
| dimensions | a matrix with no rows is `[]` and has no column count | stored, any m×n including 0 |
| `A = B` | entries only: the identities over GF(2) and GF(4) are equal | same representation, equal base domains, equal entries; other representation or base domain: error |
| `A < B` | lexicographic, any two | lexicographic; other representation or base domain: error |
| hash values | must agree for equal matrices over different fields | only need to agree within one representation and base domain |
| arithmetic and comparisons with the other kind | error | error |
| `A * B`, `A + B` with another representation or base domain | GF(2) times GF(4) gives GF(4) | error; convert with `Matrix( A, B )` |
| scalar outside the base domain, e.g. `Z(4) * M` over GF(2) | result over GF(4) | error; convert with `ChangedBaseDomain( M, GF(4) )` |
| results of library functions | list matrices, compressed where possible | input's representation and base domain |
| vectors it acts on | list vectors | vector objects from `ZeroVector( n, M )` etc. |

Strict equality also helps with hashing. For list matrices, the identity
matrices over GF(2) and GF(4) are equal, so they must have the same hash
value, and every hash function first has to bring its input into a
normal form. For matrix objects this is not necessary, so each
representation can use the hash function that suits it best.

## Consequences

- **Default representations.** For now, constructors that are not given a
  representation, such as `Matrix( GF(4), list )` or
  `IdentityMatrix( GF(4), n )`, continue to return compressed list
  matrices for fields with at most 256 elements. Later we want to change
  this default to matrix objects, in a single step. A condition for this
  is that the replacement is as fast as the current code for most
  operations; it may be acceptable if a few rarely used operations become
  a little slower. In the long run, we hope for much faster
  implementations. Work on new representations for this purpose is a
  separate project.
- **Matrix groups.** If some generators of a group are matrix objects,
  then all of them must be matrix objects, with the same representation
  and the same base domain. `Group` already checks this and raises an
  error otherwise, so we do not seem to need a new constructor for such
  groups. Functions that add generators to a group, such as
  `ClosureGroup`, must check this as well.

  `M in G` raises an error if the matrix `M` is of another kind than the
  elements of `G`, or has another representation or base domain. If it
  returned `true` instead, this would be misleading, because `M = g` and
  `M * g` raise errors for all elements `g` of `G`. The error message
  must say what differs, and how to convert `M`. It could look like this:

      Error, <M> is a matrix over GF(2), but the elements of <G> are
      matrices over GF(2^2); use 'Matrix( <M>, One( <G> ) )' to convert <M>

  As a consequence, testing whether a group of matrix objects over GF(2)
  is a subgroup of a group of matrix objects over GF(4) raises an error,
  unless one first converts its generators in this way.

  In addition, we propose to add the following for a matrix group `G`:
  - `BaseDomain( G )`, `ConstructingFilter( G )` and
    `CompatibleVectorFilter( G )` return the same as for the matrix
    `One( G )`. We still have to decide whether `G` stores these values.
  - `NaturalModule( G )` returns the vector space, or module, of all
    vectors over `BaseDomain( G )` that can be multiplied with the
    elements of `G`. This is not the same as the existing function
    `NaturalGModule( G )`, which returns a module for use with the
    MeatAxe, that is, a record that contains the generators of `G`.

    The result is `FullRowModule( CompatibleVectorFilter( G ),
    BaseDomain( G ), DegreeOfMatrixGroup( G ) )`. For this,
    `FullRowModule` and its synonym `FullRowSpace` get a variant that
    takes the representation of the vectors as the first argument, see
    item 7. Currently a full row module stores only its base domain and
    the length of its vectors, and all its methods create list vectors.
    The new variant will store a zero vector and create the other vectors
    from it. Without a representation, `FullRowModule( R, n )` and `R^n`
    keep returning modules of list vectors.

    Subspaces and bases of `NaturalModule( G )` must work as well, so
    subspaces will also store a zero vector. Currently spaces of vector
    objects mostly do not work. For example, if the elements of `G` are
    in `IsGenericMatrixRep` over `GF(5)`, then
    `Dimension( VectorSpace( GF(5), RowsOfMatrix( One( G ) ) ) )` raises
    an error, because `SemiEchelonMat` tries to convert the vectors into
    a compressed matrix.
  - `Orbits( G )` and `OrbitsDomain( G )`, without a second argument,
    compute the orbits of `G` on `NaturalModule( G )`. Currently they
    raise an error for matrix groups. They will still do so if the
    natural module is infinite.
  - `DegreeOfMatrixGroup( G )` and `Degree( G )` return the number of
    rows of the matrices in `G`. The irredsol package already provides
    both. Currently the GAP library calls this number
    `DimensionOfMatrixGroup( G )`. However, the dimension of a matrix
    group usually means something else, for example for Lie groups. The
    old name is documented, so we will keep it as a synonym.
- **Groups acting on vectors.** Library functions that compute with the
  action of a matrix group on vectors, for example in order to find a
  nice monomorphism, will use vector objects that fit the matrices in the
  group.
- **MeatAxe.** If the matrices of a module are matrix objects, then the
  MeatAxe functions will return matrices and vectors that fit them.

  Apart from that, the MeatAxe still essentially follows the conventions
  of GAP 3: modules are records, and most functions are components of the
  record `MTX`. At some point it may be time to introduce proper objects
  for MeatAxe modules. This is not part of the plan described here.
- **`ImmutableMatrix( F, M )` no longer changes `M`,** and
  `ImmutableVector( F, v )` no longer changes `v`. Currently
  `ImmutableMatrix` may replace a plain list matrix `M` by a compressed
  matrix in place, and so do functions that call it, such as
  `MinimalPolynomial( M )`. A compressed matrix stores its field. Hence
  if the entries of `M` lie in a subfield of the field one works over,
  then `ZeroVector( n, M )` is over this subfield afterwards. Callers
  will have to use the result of `ImmutableMatrix`, and not `M`. As
  before, `M` may change if the optional third argument is `true`. The
  same holds for vectors.
- **Results of `SemiEchelonMat`.** The function `SemiEchelonMat` returns a
  record that contains a list of vectors, not a matrix. This stays as it
  is, because existing code relies on it. For a matrix object, the
  components `vectors`, `coeffs` and `relations` of this record and of the
  one returned by `SemiEchelonMatTransformation` are lists of vector
  objects. In contrast, `NullspaceMat`, `BaseMat` and `TriangulizedMat`
  return matrix objects.
- **`CompatibleVector` will be deprecated.** The call
  `CompatibleVector( M )` returns the same as
  `ZeroVector( NumberRows( M ), M )`, but neither the name nor the
  arguments tell what the result is or how long it is. Use `ZeroVector`
  instead, or `Vector( list, M )` if the entries are known.
- **`PositionLastNonZero` will be deprecated.** No code in the GAP
  library uses it. Among the packages, only cvec does, and it declares
  the operation itself. If other code turns out to need this operation,
  we can keep it.
- **Packages.** About a dozen packages have to be adapted, see the next
  section.

## Packages

The following is based on reading the code of the current versions of
these packages. Except for nofoma and homalg, we have not confirmed it
by running their tests.

The tests of the following packages will fail if the package is not
adapted:

- **cvec.** The matrices and vectors of this package are both lists and
  matrix objects, so it has to be decided which of the two they will be.
  Moreover, `NewMatrix` for these matrices must accept compressed vectors
  as rows. The operations for echelon forms and `CleanRow` are currently
  declared for `IsRowListMatrix` and `IsVectorObj`, and must be extended
  to list matrices and list vectors. This affects about 40 lines.
- **FinInG.** This package uses cvec, and needs no further changes as
  long as the matrices and vectors of cvec remain lists. Otherwise, there
  are 8 places that multiply vectors from cvec with list matrices, and
  about 15 places that use matrices from cvec as lists. In these places,
  one of the operands has to be converted.
- **semigroups.** This package uses `IsMatrixObj` in about 20 places to
  recognise matrices over finite fields. After the change, this no longer
  covers compressed matrices, so it has to use `IsMatrixOrMatrixObj`
  instead. To support all matrix objects, it should also create its
  results via `Matrix( list, M )`, and avoid `M[i]`.
- **nofoma.** `JordanChevalleyDecMatF( A )` creates companion matrices
  via `ZeroMatrix( F, n, n )`, that is, without an example object. Over
  the rationals and over fields with more than 256 elements, these are
  matrix objects. If `A` is a list matrix, the function then copies their
  entries into another list matrix, which will raise an error. This causes
  8 failures in the tests of nofoma 1.0.1. The package should use
  `ZeroMatrix( n, n, A )` instead. In order to support matrix objects, it
  also has to avoid `M[i]`, which it uses in about 13 places, and
  `CompatibleVector`, which it uses twice.

The following packages will continue to work for list matrices, but need
changes in order to support matrix objects:

- **recog.** With about 70 places, this package needs the most changes.
  It converts bases computed by the MeatAxe with `ConvertToMatrixRep`, and
  then multiplies them with group elements. It also starts orbits with
  vectors obtained via `One( g )[1]`. It can use `Matrix( B, g )`,
  `ZeroVector( d, g )` and `StandardBasisVector` instead. Most of the
  conversions are no longer needed once the MeatAxe returns matrices that
  fit the module.
- **forms.** The package stores the matrix of a form as a list matrix,
  and multiplies it with group elements in 22 places, for example for
  `GO`, `GU` and `SU` with a given form, and in `PreservedForms`. It
  should convert this matrix once, via `Matrix( gram, g )`. The code for
  `Sp` already does this. A development version of the package contains
  further changes in this direction.
- **orb.** The package has no hash functions for vector objects and
  matrix objects. It also accesses rows via `M[i]` in 5 places.
- **genss.** The package accesses rows via `M[i]` in 9 places, often only
  to get a vector of the right kind. It can use `ZeroVector( d, g )` and
  `RowOfMatrix` instead.
- **matgrp.** In 8 places, the package multiplies list matrices or list
  vectors with group elements, or accesses the rows of matrix objects.
- **utils.** The package accesses rows of results of `ExtractSubMatrix`
  and `MutableCopyMatrix` in 8 places.
- **ClassicalMaximals.** For some large fields, the package combines list
  matrices and matrix objects in two places.
- **AtlasRep.** `MeatAxeString` uses `Length( M )` and `M[1]`, and should
  use `NumberRows` and `NumberColumns` instead.

The matrices of the **homalg** packages are in the filter `IsMatrixObj`,
but have no `ConstructingFilter`, which will be required. The pull request
homalg-project/homalg_project#641 adds it.

## How we get there

1. Agree on the design described in this document.
2. Rewrite the manual chapter "Vector and Matrix Objects" such that it
   describes the new design. A draft exists.
3. Add everything that does not depend on the rest of the plan right
   away, in separate pull requests, in order to keep the remaining
   change small. Candidates are `DegreeOfMatrixGroup` and `Degree`,
   `NaturalModule` and the orbits on it, functions for stacking
   matrices, `IsScalarMatrix`, the operation for Frobenius maps, echelon
   bases, `RowSpace`, variants of `FullRowSpace` and of the functions
   for classical groups that take a representation, and the
   documentation of `DirectSumMat`.
4. Write the code for the rest on one branch. This includes changes to
   the affected packages, as far as possible. Adapting real code will
   show what is still missing in the interface.
5. Discuss the necessary changes with the maintainers of the packages. If
   a change works with both the old and the new version of GAP, the
   package can release it early. GAP makes the switch once all affected
   packages are ready.
6. Split the branch into several pull requests for review.

## An alternative we do not want to pursue

Instead of changing the meaning of `IsMatrixObj` and `IsVectorObj`, we
could add new filters, say `IsMatObj` and `IsVecObj`, for which the rules
described above hold. Then packages would not have to change right away.
However, GAP would have two overlapping interfaces that both have to be
documented and maintained. We would want to remove the old one
eventually, and then the packages would have to change after all.
Therefore we prefer to change the existing filters, and to adapt the
affected packages at the same time.

## Open questions

- **Do we need vector objects?** We could use matrices with one row or
  one column instead, as OSCAR does. Then there would be no question
  which vectors fit which matrices. On the other hand, vector objects
  have the advantage that they are neither rows nor columns, so the same
  vector can be multiplied with a matrix from both sides, and `v * v` is
  the scalar product. With matrices one would have to transpose one of
  the operands. Also, a lot of existing code computes with vectors, for
  example in order to compute orbits. For now we assume that we keep
  vector objects. Of course, everybody is free to use matrices with one
  row or one column where this is more convenient.
- **What are good names for the functions that stack matrices?** The
  current proposal is `VerticalJoin` and `HorizontalJoin`. These names
  are used by Magma, and by no GAP package.
- **What are good names for the new in-place operations?** The current
  proposals are `SetToZero`, `SetToOne` and `AddMatrixProduct`. The names
  `SetZero` and `SetOne` are not available, because they are the setters
  of the attributes `Zero` and `One`. The operation that adds a product
  `v * M` to a vector does not have a name yet.
- **What are good names for the functions for echelon bases?** The current
  proposals are listed above.
- **How are matrix objects printed?**

## Status (December 2026)

The change that compressed matrices and vectors are no longer matrix
objects and vector objects exists on the branch
`mh-ai/compressed-not-matobj-v2`, and was tested with the packages
distributed with GAP. The following pull requests are related:

- merged: `Trace` for matrix objects (#6883), objects with memory (#6919);
- open bug fixes: matrices over residue class rings (#6886), a clear
  error for products of `IsPlistVectorRep` vectors with matrix objects
  whose vectors are in another representation (#6932);
- waiting for an agreement on this design: `Vector( list, M )` and
  `RowOfMatrix` (#6884), and `CompatibleVectorFilter` for all matrix
  objects (#6933).
