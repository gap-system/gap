/* C file produced by GAC */
#include "compiled.h"
#define FILE_CRC  "-104120475"

/* global variables used in handlers */
static GVar G_test__list;
static Obj  GF_test__list;
static GVar G_Display;
static Obj  GF_Display;
static GVar G_IsIdenticalObj;
static Obj  GF_IsIdenticalObj;
static GVar G_test__rec;
static Obj  GF_test__rec;
static GVar G_inner;
static Obj  GF_inner;
static GVar G_test__nested;
static Obj  GF_test__nested;
static GVar G_test__partial;
static Obj  GF_test__partial;
static GVar G_RecNames;
static Obj  GF_RecNames;
static GVar G_runtest;

/* record names used in handlers */
static RNam R_a;
static RNam R_b;
static RNam R_c;

/* information for the functions */
static Obj  NameFunc[8];
static Obj FileName;

/* handler for function 2 */
static Obj  HdlrFunc2 (
 Obj  self )
{
 Obj l_x = 0;
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 (void)l_x;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* x := [ 1, ~ ]; */
 t_1 = NEW_PLIST( T_PLIST, 2 );
 t_2 = STATE(Tilde);
 STATE(Tilde) = t_1;
 ASS_LIST( t_1, 1, INTOBJ_INT(1) );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_3 = STATE(Tilde);
 ASS_LIST( t_1, 2, t_3 );
 STATE(Tilde) = t_2;
 l_x = t_1;
 
 /* Display( x ); */
 t_1 = GF_Display;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, l_x );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_x ) );
 }
 
 /* Display( IsIdenticalObj( x[2], x ) ); */
 t_1 = GF_Display;
 t_3 = GF_IsIdenticalObj;
 C_ELM_LIST_FPL( t_4, l_x, INTOBJ_INT(2) )
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_2ARGS( t_3, t_4, l_x );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( t_4, l_x ) );
 }
 CHECK_FUNC_RESULT( t_2 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* x := [ [ 1, 2 ], ~[1] ]; */
 t_1 = NEW_PLIST( T_PLIST, 2 );
 t_2 = STATE(Tilde);
 STATE(Tilde) = t_1;
 t_3 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_3, 2 );
 SET_ELM_PLIST( t_3, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_3, 2, INTOBJ_INT(2) );
 ASS_LIST( t_1, 1, t_3 );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_4 = STATE(Tilde);
 C_ELM_LIST_FPL( t_3, t_4, INTOBJ_INT(1) )
 ASS_LIST( t_1, 2, t_3 );
 STATE(Tilde) = t_2;
 l_x = t_1;
 
 /* Display( x ); */
 t_1 = GF_Display;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, l_x );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_x ) );
 }
 
 /* return; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return 0;
}

/* handler for function 3 */
static Obj  HdlrFunc3 (
 Obj  self )
{
 Obj l_x = 0;
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 (void)l_x;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* x := rec(
    a := 1,
    b := ~.a,
    c := ~ ); */
 t_1 = NEW_PREC( 3 );
 t_2 = STATE(Tilde);
 STATE(Tilde) = t_1;
 t_3 = (Obj)R_a;
 AssPRec( t_1, (UInt)t_3, INTOBJ_INT(1) );
 t_3 = (Obj)R_b;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_5 = STATE(Tilde);
 t_4 = ELM_REC( t_5, R_a );
 AssPRec( t_1, (UInt)t_3, t_4 );
 t_3 = (Obj)R_c;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_4 = STATE(Tilde);
 AssPRec( t_1, (UInt)t_3, t_4 );
 SortPRecRNam( t_1 );
 STATE(Tilde) = t_2;
 l_x = t_1;
 
 /* Display( x ); */
 t_1 = GF_Display;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, l_x );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_x ) );
 }
 
 /* Display( IsIdenticalObj( x.c, x ) ); */
 t_1 = GF_Display;
 t_3 = GF_IsIdenticalObj;
 t_4 = ELM_REC( l_x, R_c );
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_2ARGS( t_3, t_4, l_x );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( t_4, l_x ) );
 }
 CHECK_FUNC_RESULT( t_2 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* return; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return 0;
}

/* handler for function 4 */
static Obj  HdlrFunc4 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return [ 2, ~[1] ]; */
 t_1 = NEW_PLIST( T_PLIST, 2 );
 t_2 = STATE(Tilde);
 STATE(Tilde) = t_1;
 ASS_LIST( t_1, 1, INTOBJ_INT(2) );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_4 = STATE(Tilde);
 C_ELM_LIST_FPL( t_3, t_4, INTOBJ_INT(1) )
 ASS_LIST( t_1, 2, t_3 );
 STATE(Tilde) = t_2;
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
}

/* handler for function 5 */
static Obj  HdlrFunc5 (
 Obj  self )
{
 Obj l_x = 0;
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Obj t_6 = 0;
 (void)l_x;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* x := [ 1, [ 2, ~[1] ], inner(  ), rec(
        a := 3,
        b := ~[1] ), ~[1] ]; */
 t_1 = NEW_PLIST( T_PLIST, 5 );
 t_2 = STATE(Tilde);
 STATE(Tilde) = t_1;
 ASS_LIST( t_1, 1, INTOBJ_INT(1) );
 t_3 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_3, 2 );
 SET_ELM_PLIST( t_3, 1, INTOBJ_INT(2) );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_5 = STATE(Tilde);
 C_ELM_LIST_FPL( t_4, t_5, INTOBJ_INT(1) )
 SET_ELM_PLIST( t_3, 2, t_4 );
 ASS_LIST( t_1, 2, t_3 );
 t_4 = GF_inner;
 if ( TNUM_OBJ( t_4 ) == T_FUNCTION ) {
  t_3 = CALL_0ARGS( t_4 );
 }
 else {
  t_3 = DoOperation2Args( CallFuncListOper, t_4, NewPlistFromArgs( ) );
 }
 CHECK_FUNC_RESULT( t_3 );
 ASS_LIST( t_1, 3, t_3 );
 t_3 = NEW_PREC( 2 );
 t_4 = (Obj)R_a;
 AssPRec( t_3, (UInt)t_4, INTOBJ_INT(3) );
 t_4 = (Obj)R_b;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_6 = STATE(Tilde);
 C_ELM_LIST_FPL( t_5, t_6, INTOBJ_INT(1) )
 AssPRec( t_3, (UInt)t_4, t_5 );
 SortPRecRNam( t_3 );
 ASS_LIST( t_1, 4, t_3 );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_4 = STATE(Tilde);
 C_ELM_LIST_FPL( t_3, t_4, INTOBJ_INT(1) )
 ASS_LIST( t_1, 5, t_3 );
 STATE(Tilde) = t_2;
 l_x = t_1;
 
 /* Display( x ); */
 t_1 = GF_Display;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, l_x );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_x ) );
 }
 
 /* return; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return 0;
}

/* handler for function 6 */
static Obj  HdlrFunc6 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Obj t_6 = 0;
 Obj t_7 = 0;
 Obj t_8 = 0;
 Obj t_9 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Display( [ 1, 2, Length( ~ ) ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST, 3 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 ASS_LIST( t_2, 1, INTOBJ_INT(1) );
 ASS_LIST( t_2, 2, INTOBJ_INT(2) );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_5 = STATE(Tilde);
 C_LEN_LIST_FPL( t_4, t_5 )
 ASS_LIST( t_2, 3, t_4 );
 STATE(Tilde) = t_3;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( [ Length( ~ ), 2 ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST, 2 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_5 = STATE(Tilde);
 C_LEN_LIST_FPL( t_4, t_5 )
 ASS_LIST( t_2, 1, t_4 );
 ASS_LIST( t_2, 2, INTOBJ_INT(2) );
 STATE(Tilde) = t_3;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( rec(
    a := [ RecNames( ~ ) ],
    b := rec(
        c := RecNames( ~ ) ) ) ); */
 t_1 = GF_Display;
 t_2 = NEW_PREC( 2 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 t_4 = (Obj)R_a;
 t_5 = NEW_PLIST( T_PLIST, 1 );
 SET_LEN_PLIST( t_5, 1 );
 t_7 = GF_RecNames;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_8 = STATE(Tilde);
 if ( TNUM_OBJ( t_7 ) == T_FUNCTION ) {
  t_6 = CALL_1ARGS( t_7, t_8 );
 }
 else {
  t_6 = DoOperation2Args( CallFuncListOper, t_7, NewPlistFromArgs( t_8 ) );
 }
 CHECK_FUNC_RESULT( t_6 );
 SET_ELM_PLIST( t_5, 1, t_6 );
 AssPRec( t_2, (UInt)t_4, t_5 );
 t_4 = (Obj)R_b;
 t_5 = NEW_PREC( 1 );
 t_6 = (Obj)R_c;
 t_8 = GF_RecNames;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_9 = STATE(Tilde);
 if ( TNUM_OBJ( t_8 ) == T_FUNCTION ) {
  t_7 = CALL_1ARGS( t_8, t_9 );
 }
 else {
  t_7 = DoOperation2Args( CallFuncListOper, t_8, NewPlistFromArgs( t_9 ) );
 }
 CHECK_FUNC_RESULT( t_7 );
 AssPRec( t_5, (UInt)t_6, t_7 );
 SortPRecRNam( t_5 );
 AssPRec( t_2, (UInt)t_4, t_5 );
 SortPRecRNam( t_2 );
 STATE(Tilde) = t_3;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* return; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return 0;
}

/* handler for function 7 */
static Obj  HdlrFunc7 (
 Obj  self )
{
 Obj t_1 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* test_list(  ); */
 t_1 = GF_test__list;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_0ARGS( t_1 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( ) );
 }
 
 /* test_rec(  ); */
 t_1 = GF_test__rec;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_0ARGS( t_1 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( ) );
 }
 
 /* test_nested(  ); */
 t_1 = GF_test__nested;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_0ARGS( t_1 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( ) );
 }
 
 /* test_partial(  ); */
 t_1 = GF_test__partial;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_0ARGS( t_1 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( ) );
 }
 
 /* return; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return 0;
}

/* handler for function 1 */
static Obj  HdlrFunc1 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* test_list := function (  )
      local x;
      x := [ 1, ~ ];
      Display( x );
      Display( IsIdenticalObj( x[2], x ) );
      x := [ [ 1, 2 ], ~[1] ];
      Display( x );
      return;
  end; */
 t_1 = NewFunction( NameFunc[2], 0, 0, HdlrFunc2 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 3);
 SET_ENDLINE_BODY(t_2, 12);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__list, t_1 );
 
 /* test_rec := function (  )
      local x;
      x := rec(
          a := 1,
          b := ~.a,
          c := ~ );
      Display( x );
      Display( IsIdenticalObj( x.c, x ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[3], 0, 0, HdlrFunc3 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 14);
 SET_ENDLINE_BODY(t_2, 20);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__rec, t_1 );
 
 /* inner := function (  )
      return [ 2, ~[1] ];
  end; */
 t_1 = NewFunction( NameFunc[4], 0, 0, HdlrFunc4 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 22);
 SET_ENDLINE_BODY(t_2, 24);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_inner, t_1 );
 
 /* test_nested := function (  )
      local x;
      x := [ 1, [ 2, ~[1] ], inner(  ), rec(
              a := 3,
              b := ~[1] ), ~[1] ];
      Display( x );
      return;
  end; */
 t_1 = NewFunction( NameFunc[5], 0, 0, HdlrFunc5 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 28);
 SET_ENDLINE_BODY(t_2, 33);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__nested, t_1 );
 
 /* test_partial := function (  )
      Display( [ 1, 2, Length( ~ ) ] );
      Display( [ Length( ~ ), 2 ] );
      Display( rec(
          a := [ RecNames( ~ ) ],
          b := rec(
              c := RecNames( ~ ) ) ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[6], 0, 0, HdlrFunc6 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 37);
 SET_ENDLINE_BODY(t_2, 41);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__partial, t_1 );
 
 /* runtest := function (  )
      test_list(  );
      test_rec(  );
      test_nested(  );
      test_partial(  );
      return;
  end; */
 t_1 = NewFunction( NameFunc[7], 0, 0, HdlrFunc7 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 43);
 SET_ENDLINE_BODY(t_2, 48);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_runtest, t_1 );
 
 /* return; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return 0;
}

/* 'PostRestore' restore gvars, rnams, functions */
static Int PostRestore ( StructInitInfo * module )
{
 
 /* global variables used in handlers */
 G_test__list = GVarName( "test_list" );
 G_Display = GVarName( "Display" );
 G_IsIdenticalObj = GVarName( "IsIdenticalObj" );
 G_test__rec = GVarName( "test_rec" );
 G_inner = GVarName( "inner" );
 G_test__nested = GVarName( "test_nested" );
 G_test__partial = GVarName( "test_partial" );
 G_RecNames = GVarName( "RecNames" );
 G_runtest = GVarName( "runtest" );
 
 /* record names used in handlers */
 R_a = RNamName( "a" );
 R_b = RNamName( "b" );
 R_c = RNamName( "c" );
 
 /* information for the functions */
 NameFunc[1] = 0;
 NameFunc[2] = 0;
 NameFunc[3] = 0;
 NameFunc[4] = 0;
 NameFunc[5] = 0;
 NameFunc[6] = 0;
 NameFunc[7] = 0;
 
 return 0;
 
}


/* 'InitKernel' sets up data structures, fopies, copies, handlers */
static Int InitKernel ( StructInitInfo * module )
{
 
 /* global variables used in handlers */
 InitFopyGVar( "test_list", &GF_test__list );
 InitFopyGVar( "Display", &GF_Display );
 InitFopyGVar( "IsIdenticalObj", &GF_IsIdenticalObj );
 InitFopyGVar( "test_rec", &GF_test__rec );
 InitFopyGVar( "inner", &GF_inner );
 InitFopyGVar( "test_nested", &GF_test__nested );
 InitFopyGVar( "test_partial", &GF_test__partial );
 InitFopyGVar( "RecNames", &GF_RecNames );
 
 /* information for the functions */
 InitGlobalBag( &FileName, "tilde.g:FileName("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc1, "tilde.g:HdlrFunc1("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[1]), "tilde.g:NameFunc[1]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc2, "tilde.g:HdlrFunc2("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[2]), "tilde.g:NameFunc[2]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc3, "tilde.g:HdlrFunc3("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[3]), "tilde.g:NameFunc[3]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc4, "tilde.g:HdlrFunc4("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[4]), "tilde.g:NameFunc[4]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc5, "tilde.g:HdlrFunc5("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[5]), "tilde.g:NameFunc[5]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc6, "tilde.g:HdlrFunc6("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[6]), "tilde.g:NameFunc[6]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc7, "tilde.g:HdlrFunc7("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[7]), "tilde.g:NameFunc[7]("FILE_CRC")" );
 
 return 0;
 
}

/* 'InitLibrary' sets up gvars, rnams, functions */
static Int InitLibrary ( StructInitInfo * module )
{
 Obj func1;
 Obj body1;
 
 /* Complete Copy/Fopy registration */
 UpdateCopyFopyInfo();
 FileName = MakeImmString( "tilde.g" );
 PostRestore(module);
 
 /* create all the functions defined in this module */
 func1 = NewFunction(NameFunc[1],0,0,HdlrFunc1);
 SET_ENVI_FUNC( func1, STATE(CurrLVars) );
 body1 = NewFunctionBody();
 SET_BODY_FUNC( func1, body1 );
 CALL_0ARGS( func1 );
 
 return 0;
 
}

/* <name> returns the description of this module */
static StructInitInfo module = {
 .type        = MODULE_DYNAMIC,
 .name        = "tilde.g",
 .crc         = -104120475,
 .initKernel  = InitKernel,
 .initLibrary = InitLibrary,
 .postRestore = PostRestore,
};

StructInitInfo * Init__Dynamic ( void )
{
 return &module;
}

/* compiled code ends here */
