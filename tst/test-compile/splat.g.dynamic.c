/* C file produced by GAC */
#include "compiled.h"
#define FILE_CRC  "132208961"

/* global variables used in handlers */
static GVar G_PushOptions;
static Obj  GF_PushOptions;
static GVar G_PopOptions;
static Obj  GF_PopOptions;
static GVar G_fail;
static Obj  GC_fail;
static GVar G_Print;
static Obj  GF_Print;
static GVar G_CALL__WITH__CATCH;
static Obj  GF_CALL__WITH__CATCH;
static GVar G_lists;
static Obj  GC_lists;
static Obj  GF_lists;
static GVar G_Display;
static Obj  GF_Display;
static GVar G_pack;
static Obj  GC_pack;
static GVar G_extend;
static Obj  GF_extend;
static GVar G_Append;
static Obj  GF_Append;
static GVar G_tilde;
static Obj  GF_tilde;
static GVar G_RecNames;
static Obj  GF_RecNames;
static GVar G_calls;
static Obj  GC_calls;
static Obj  GF_calls;
static GVar G_options;
static Obj  GF_options;
static GVar G_Remove;
static Obj  GF_Remove;
static GVar G_ValueOption;
static Obj  GF_ValueOption;
static GVar G_customSplat;
static Obj  GC_customSplat;
static GVar G_global__calls;
static Obj  GF_global__calls;
static GVar G_runtest;
static GVar G_BreakOnError;
static GVar G_NewCategory;
static Obj  GF_NewCategory;
static GVar G_IsFunction;
static Obj  GC_IsFunction;
static GVar G_InstallMethod;
static Obj  GF_InstallMethod;
static GVar G_CallFuncList;
static Obj  GC_CallFuncList;
static GVar G_IsList;
static Obj  GC_IsList;
static GVar G_Objectify;
static Obj  GF_Objectify;
static GVar G_NewType;
static Obj  GF_NewType;
static GVar G_NewFamily;
static Obj  GF_NewFamily;
static GVar G_IsPositionalObjectRep;
static Obj  GC_IsPositionalObjectRep;

/* record names used in handlers */
static RNam R_a;
static RNam R_foo;

/* information for the functions */
static Obj  NameFunc[12];
static Obj FileName;

/* handler for function 2 */
static Obj  HdlrFunc2 (
 Obj  self,
 Obj  a_x,
 Obj  a_e )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Display( [ x... ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST_EMPTY, 1 );
 t_3 = INTOBJ_INT(1);
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + SplatIntoList( t_2, INT_INTOBJ(t_3), a_x ) );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( [ 0, x..., 4, e..., x... ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST_EMPTY, 5 );
 t_3 = INTOBJ_INT(1);
 ASS_LIST( t_2, INT_INTOBJ(t_3), INTOBJ_INT(0) );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + 1 );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + SplatIntoList( t_2, INT_INTOBJ(t_3), a_x ) );
 ASS_LIST( t_2, INT_INTOBJ(t_3), INTOBJ_INT(4) );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + 1 );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + SplatIntoList( t_2, INT_INTOBJ(t_3), a_e ) );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + SplatIntoList( t_2, INT_INTOBJ(t_3), a_x ) );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( [ e... ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST_EMPTY, 1 );
 t_3 = INTOBJ_INT(1);
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + SplatIntoList( t_2, INT_INTOBJ(t_3), a_e ) );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( [ 0,, x...,, 4 ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST_EMPTY, 5 );
 t_3 = INTOBJ_INT(1);
 ASS_LIST( t_2, INT_INTOBJ(t_3), INTOBJ_INT(0) );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + 1 );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + 1 );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + SplatIntoList( t_2, INT_INTOBJ(t_3), a_x ) );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + 1 );
 ASS_LIST( t_2, INT_INTOBJ(t_3), INTOBJ_INT(4) );
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + 1 );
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

/* handler for function 3 */
static Obj  HdlrFunc3 (
 Obj  self,
 Obj  a_a )
{
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return a; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return a_a;
}

/* handler for function 4 */
static Obj  HdlrFunc4 (
 Obj  self,
 Obj  a_x )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Append( x, [ 2, 3 ] ); */
 t_1 = GF_Append;
 t_2 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_2, 2 );
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(2) );
 SET_ELM_PLIST( t_2, 2, INTOBJ_INT(3) );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, a_x, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( a_x, t_2 ) );
 }
 
 /* return x; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return a_x;
}

/* handler for function 5 */
static Obj  HdlrFunc5 (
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
 Obj t_10 = 0;
 Obj t_11 = 0;
 Obj t_12 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Display( [ 1, ~... ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST, 2 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 t_4 = INTOBJ_INT(1);
 ASS_LIST( t_2, INT_INTOBJ(t_4), INTOBJ_INT(1) );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + 1 );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_5 = STATE(Tilde);
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_2, INT_INTOBJ(t_4), t_5 ) );
 STATE(Tilde) = t_3;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( [ 1, extend( ~ )... ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST, 2 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 t_4 = INTOBJ_INT(1);
 ASS_LIST( t_2, INT_INTOBJ(t_4), INTOBJ_INT(1) );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + 1 );
 t_6 = GF_extend;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_7 = STATE(Tilde);
 if ( TNUM_OBJ( t_6 ) == T_FUNCTION ) {
  t_5 = CALL_1ARGS( t_6, t_7 );
 }
 else {
  t_5 = DoOperation2Args( CallFuncListOper, t_6, NewPlistFromArgs( t_7 ) );
 }
 CHECK_FUNC_RESULT( t_5 );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_2, INT_INTOBJ(t_4), t_5 ) );
 STATE(Tilde) = t_3;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( [ 1, pack( ~... ) ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_2, 2 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(1) );
 t_5 = GC_pack;
 CHECK_BOUND( t_5, "pack" );
 t_6 = NEW_PLIST( T_PLIST, 1 );
 t_7 = INTOBJ_INT(1);
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_8 = STATE(Tilde);
 t_7 = INTOBJ_INT( INT_INTOBJ(t_7) + SplatIntoList( t_6, INT_INTOBJ(t_7), t_8 ) );
 t_4 = CallFuncList( t_5, t_6 );
 CHECK_FUNC_RESULT( t_4 );
 SET_ELM_PLIST( t_2, 2, t_4 );
 STATE(Tilde) = t_3;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( [ [ 1, 2 ], ~[1]..., [ 0, ~[1]... ] ] ); */
 t_1 = GF_Display;
 t_2 = NEW_PLIST( T_PLIST, 3 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 t_4 = INTOBJ_INT(1);
 t_5 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_5, 2 );
 SET_ELM_PLIST( t_5, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_5, 2, INTOBJ_INT(2) );
 ASS_LIST( t_2, INT_INTOBJ(t_4), t_5 );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + 1 );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_6 = STATE(Tilde);
 C_ELM_LIST_FPL( t_5, t_6, INTOBJ_INT(1) )
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_2, INT_INTOBJ(t_4), t_5 ) );
 t_5 = NEW_PLIST( T_PLIST_EMPTY, 2 );
 t_6 = INTOBJ_INT(1);
 ASS_LIST( t_5, INT_INTOBJ(t_6), INTOBJ_INT(0) );
 t_6 = INTOBJ_INT( INT_INTOBJ(t_6) + 1 );
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_8 = STATE(Tilde);
 C_ELM_LIST_FPL( t_7, t_8, INTOBJ_INT(1) )
 t_6 = INTOBJ_INT( INT_INTOBJ(t_6) + SplatIntoList( t_5, INT_INTOBJ(t_6), t_7 ) );
 ASS_LIST( t_2, INT_INTOBJ(t_4), t_5 );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + 1 );
 STATE(Tilde) = t_3;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( rec(
    a := [ pack( RecNames( ~ )... ) ] ) ); */
 t_1 = GF_Display;
 t_2 = NEW_PREC( 1 );
 t_3 = STATE(Tilde);
 STATE(Tilde) = t_2;
 t_4 = (Obj)R_a;
 t_5 = NEW_PLIST( T_PLIST, 1 );
 SET_LEN_PLIST( t_5, 1 );
 AssPRec( t_2, (UInt)t_4, t_5 );
 t_7 = GC_pack;
 CHECK_BOUND( t_7, "pack" );
 t_8 = NEW_PLIST( T_PLIST, 1 );
 t_9 = INTOBJ_INT(1);
 t_11 = GF_RecNames;
 if ( ! STATE(Tilde) ) {
      ErrorMayQuit("'~' does not have a value here", 0, 0);
 }
 t_12 = STATE(Tilde);
 if ( TNUM_OBJ( t_11 ) == T_FUNCTION ) {
  t_10 = CALL_1ARGS( t_11, t_12 );
 }
 else {
  t_10 = DoOperation2Args( CallFuncListOper, t_11, NewPlistFromArgs( t_12 ) );
 }
 CHECK_FUNC_RESULT( t_10 );
 t_9 = INTOBJ_INT( INT_INTOBJ(t_9) + SplatIntoList( t_8, INT_INTOBJ(t_9), t_10 ) );
 t_6 = CallFuncList( t_7, t_8 );
 CHECK_FUNC_RESULT( t_6 );
 SET_ELM_PLIST( t_5, 1, t_6 );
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

/* handler for function 6 */
static Obj  HdlrFunc6 (
 Obj  self,
 Obj  a_f,
 Obj  a_x,
 Obj  a_e )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* f( x... ); */
 t_1 = NEW_PLIST( T_PLIST, 1 );
 t_2 = INTOBJ_INT(1);
 t_2 = INTOBJ_INT( INT_INTOBJ(t_2) + SplatIntoList( t_1, INT_INTOBJ(t_2), a_x ) );
 CallFuncList( a_f, t_1 );
 
 /* f( 0, x..., 4, e... ); */
 t_1 = NEW_PLIST( T_PLIST, 4 );
 t_2 = INTOBJ_INT(1);
 ASS_LIST( t_1, INT_INTOBJ(t_2), INTOBJ_INT(0) );
 t_2 = INTOBJ_INT( INT_INTOBJ(t_2) + 1 );
 t_2 = INTOBJ_INT( INT_INTOBJ(t_2) + SplatIntoList( t_1, INT_INTOBJ(t_2), a_x ) );
 ASS_LIST( t_1, INT_INTOBJ(t_2), INTOBJ_INT(4) );
 t_2 = INTOBJ_INT( INT_INTOBJ(t_2) + 1 );
 t_2 = INTOBJ_INT( INT_INTOBJ(t_2) + SplatIntoList( t_1, INT_INTOBJ(t_2), a_e ) );
 CallFuncList( a_f, t_1 );
 
 /* Display( f( x... ) ); */
 t_1 = GF_Display;
 t_3 = NEW_PLIST( T_PLIST, 1 );
 t_4 = INTOBJ_INT(1);
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_3, INT_INTOBJ(t_4), a_x ) );
 t_2 = CallFuncList( a_f, t_3 );
 CHECK_FUNC_RESULT( t_2 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( f( 0, x..., 4, e... ) ); */
 t_1 = GF_Display;
 t_3 = NEW_PLIST( T_PLIST, 4 );
 t_4 = INTOBJ_INT(1);
 ASS_LIST( t_3, INT_INTOBJ(t_4), INTOBJ_INT(0) );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + 1 );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_3, INT_INTOBJ(t_4), a_x ) );
 ASS_LIST( t_3, INT_INTOBJ(t_4), INTOBJ_INT(4) );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + 1 );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_3, INT_INTOBJ(t_4), a_e ) );
 t_2 = CallFuncList( a_f, t_3 );
 CHECK_FUNC_RESULT( t_2 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( f( e... ) ); */
 t_1 = GF_Display;
 t_3 = NEW_PLIST( T_PLIST, 1 );
 t_4 = INTOBJ_INT(1);
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_3, INT_INTOBJ(t_4), a_e ) );
 t_2 = CallFuncList( a_f, t_3 );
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

/* handler for function 7 */
static Obj  HdlrFunc7 (
 Obj  self,
 Obj  a_f,
 Obj  a_x )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Obj t_6 = 0;
 Obj t_7 = 0;
 Obj t_8 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* f( x... ); */
 t_1 = NEW_PLIST( T_PLIST, 1 );
 t_2 = INTOBJ_INT(1);
 t_2 = INTOBJ_INT( INT_INTOBJ(t_2) + SplatIntoList( t_1, INT_INTOBJ(t_2), a_x ) );
 t_2 = NEW_PREC( 1 );
 t_3 = (Obj)R_foo;
 t_5 = GF_Remove;
 if ( TNUM_OBJ( t_5 ) == T_FUNCTION ) {
  t_4 = CALL_1ARGS( t_5, a_x );
 }
 else {
  t_4 = DoOperation2Args( CallFuncListOper, t_5, NewPlistFromArgs( a_x ) );
 }
 CHECK_FUNC_RESULT( t_4 );
 AssPRec( t_2, (UInt)t_3, t_4 );
 SortPRecRNam( t_2 );
 CALL_1ARGS( GF_PushOptions, t_2 );
 CallFuncList( a_f, t_1 );
 CALL_0ARGS( GF_PopOptions );
 
 /* Display( f( [ ValueOption( "foo" ) ]... : foo := 1 ) ); */
 t_1 = GF_Display;
 t_3 = NEW_PLIST( T_PLIST, 1 );
 t_4 = INTOBJ_INT(1);
 t_5 = NEW_PLIST( T_PLIST, 1 );
 SET_LEN_PLIST( t_5, 1 );
 t_7 = GF_ValueOption;
 t_8 = MakeString( "foo" );
 if ( TNUM_OBJ( t_7 ) == T_FUNCTION ) {
  t_6 = CALL_1ARGS( t_7, t_8 );
 }
 else {
  t_6 = DoOperation2Args( CallFuncListOper, t_7, NewPlistFromArgs( t_8 ) );
 }
 CHECK_FUNC_RESULT( t_6 );
 SET_ELM_PLIST( t_5, 1, t_6 );
 t_4 = INTOBJ_INT( INT_INTOBJ(t_4) + SplatIntoList( t_3, INT_INTOBJ(t_4), t_5 ) );
 t_4 = NEW_PREC( 1 );
 t_5 = (Obj)R_foo;
 AssPRec( t_4, (UInt)t_5, INTOBJ_INT(1) );
 SortPRecRNam( t_4 );
 CALL_1ARGS( GF_PushOptions, t_4 );
 t_2 = CallFuncList( a_f, t_3 );
 CHECK_FUNC_RESULT( t_2 );
 CALL_0ARGS( GF_PopOptions );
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

/* handler for function 8 */
static Obj  HdlrFunc8 (
 Obj  self,
 Obj  a_x )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* customSplat( x... ); */
 t_1 = GC_customSplat;
 CHECK_BOUND( t_1, "customSplat" );
 t_2 = NEW_PLIST( T_PLIST, 1 );
 t_3 = INTOBJ_INT(1);
 t_3 = INTOBJ_INT( INT_INTOBJ(t_3) + SplatIntoList( t_2, INT_INTOBJ(t_3), a_x ) );
 CallFuncList( t_1, t_2 );
 
 /* Display( customSplat( x... ) ); */
 t_1 = GF_Display;
 t_3 = GC_customSplat;
 CHECK_BOUND( t_3, "customSplat" );
 t_4 = NEW_PLIST( T_PLIST, 1 );
 t_5 = INTOBJ_INT(1);
 t_5 = INTOBJ_INT( INT_INTOBJ(t_5) + SplatIntoList( t_4, INT_INTOBJ(t_5), a_x ) );
 t_2 = CallFuncList( t_3, t_4 );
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

/* handler for function 10 */
static Obj  HdlrFunc10 (
 Obj  self,
 Obj  a_a )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Print( a, "\n" ); */
 t_1 = GF_Print;
 t_2 = MakeString( "\n" );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, a_a, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( a_a, t_2 ) );
 }
 
 /* return a; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return a_a;
}

/* handler for function 11 */
static Obj  HdlrFunc11 (
 Obj  self,
 Obj  a_func,
 Obj  a_args )
{
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return args; */
 SWITCH_TO_OLD_FRAME(oldFrame);
 return a_args;
}

/* handler for function 9 */
static Obj  HdlrFunc9 (
 Obj  self )
{
 Obj l_f = 0;
 Obj l_IsCustomFunction = 0;
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Obj t_6 = 0;
 Obj t_7 = 0;
 Obj t_8 = 0;
 (void)l_f;
 (void)l_IsCustomFunction;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* BreakOnError := false; */
 t_1 = False;
 AssGVar( G_BreakOnError, t_1 );
 
 /* lists( [ 1, 2, 3 ], [  ] ); */
 t_1 = GF_lists;
 t_2 = NEW_PLIST( T_PLIST, 3 );
 SET_LEN_PLIST( t_2, 3 );
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_2, 2, INTOBJ_INT(2) );
 SET_ELM_PLIST( t_2, 3, INTOBJ_INT(3) );
 t_3 = NEW_PLIST( T_PLIST, 0 );
 SET_LEN_PLIST( t_3, 0 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2, t_3 ) );
 }
 
 /* lists( "abc", "" ); */
 t_1 = GF_lists;
 t_2 = MakeString( "abc" );
 t_3 = MakeString( "" );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2, t_3 ) );
 }
 
 /* CALL_WITH_CATCH( lists, [ 1, [  ] ] ); */
 t_1 = GF_CALL__WITH__CATCH;
 t_2 = GC_lists;
 CHECK_BOUND( t_2, "lists" );
 t_3 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_3, 2 );
 SET_ELM_PLIST( t_3, 1, INTOBJ_INT(1) );
 t_4 = NEW_PLIST( T_PLIST, 0 );
 SET_LEN_PLIST( t_4, 0 );
 SET_ELM_PLIST( t_3, 2, t_4 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2, t_3 ) );
 }
 
 /* tilde(  ); */
 t_1 = GF_tilde;
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_0ARGS( t_1 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( ) );
 }
 
 /* f := function ( a... )
      Print( a, "\n" );
      return a;
  end; */
 t_1 = NewFunction( NameFunc[10], -1, NewPlistFromArgs(MakeImmString("a")), HdlrFunc10 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 51);
 SET_ENDLINE_BODY(t_2, 51);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 l_f = t_1;
 
 /* calls( f, [ 1, 2, 3 ], [  ] ); */
 t_1 = GF_calls;
 t_2 = NEW_PLIST( T_PLIST, 3 );
 SET_LEN_PLIST( t_2, 3 );
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_2, 2, INTOBJ_INT(2) );
 SET_ELM_PLIST( t_2, 3, INTOBJ_INT(3) );
 t_3 = NEW_PLIST( T_PLIST, 0 );
 SET_LEN_PLIST( t_3, 0 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_3ARGS( t_1, l_f, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_f, t_2, t_3 ) );
 }
 
 /* calls( f, [ 1 .. 3 ], "" ); */
 t_1 = GF_calls;
 t_2 = Range2Check( INTOBJ_INT(1), INTOBJ_INT(3) );
 t_3 = MakeString( "" );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_3ARGS( t_1, l_f, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_f, t_2, t_3 ) );
 }
 
 /* CALL_WITH_CATCH( calls, [ f, rec(
         ), [  ] ] ); */
 t_1 = GF_CALL__WITH__CATCH;
 t_2 = GC_calls;
 CHECK_BOUND( t_2, "calls" );
 t_3 = NEW_PLIST( T_PLIST, 3 );
 SET_LEN_PLIST( t_3, 3 );
 SET_ELM_PLIST( t_3, 1, l_f );
 t_4 = NEW_PREC( 0 );
 SET_ELM_PLIST( t_3, 2, t_4 );
 SortPRecRNam( t_4 );
 t_4 = NEW_PLIST( T_PLIST, 0 );
 SET_LEN_PLIST( t_4, 0 );
 SET_ELM_PLIST( t_3, 3, t_4 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2, t_3 ) );
 }
 
 /* CALL_WITH_CATCH( calls, [ f, [ 1,, 3 ], [  ] ] ); */
 t_1 = GF_CALL__WITH__CATCH;
 t_2 = GC_calls;
 CHECK_BOUND( t_2, "calls" );
 t_3 = NEW_PLIST( T_PLIST, 3 );
 SET_LEN_PLIST( t_3, 3 );
 SET_ELM_PLIST( t_3, 1, l_f );
 t_4 = NEW_PLIST( T_PLIST, 3 );
 SET_LEN_PLIST( t_4, 3 );
 SET_ELM_PLIST( t_3, 2, t_4 );
 SET_ELM_PLIST( t_4, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_4, 3, INTOBJ_INT(3) );
 t_4 = NEW_PLIST( T_PLIST, 0 );
 SET_LEN_PLIST( t_4, 0 );
 SET_ELM_PLIST( t_3, 3, t_4 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2, t_3 ) );
 }
 
 /* options( f, [ 1, 2 ] ); */
 t_1 = GF_options;
 t_2 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_2, 2 );
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_2, 2, INTOBJ_INT(2) );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, l_f, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_f, t_2 ) );
 }
 
 /* IsCustomFunction := NewCategory( "IsCustomFunction", IsFunction ); */
 t_2 = GF_NewCategory;
 t_3 = MakeString( "IsCustomFunction" );
 t_4 = GC_IsFunction;
 CHECK_BOUND( t_4, "IsFunction" );
 if ( TNUM_OBJ( t_2 ) == T_FUNCTION ) {
  t_1 = CALL_2ARGS( t_2, t_3, t_4 );
 }
 else {
  t_1 = DoOperation2Args( CallFuncListOper, t_2, NewPlistFromArgs( t_3, t_4 ) );
 }
 CHECK_FUNC_RESULT( t_1 );
 l_IsCustomFunction = t_1;
 
 /* InstallMethod( CallFuncList, [ IsCustomFunction, IsList ], function ( func, args )
      return args;
  end ); */
 t_1 = GF_InstallMethod;
 t_2 = GC_CallFuncList;
 CHECK_BOUND( t_2, "CallFuncList" );
 t_3 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_3, 2 );
 SET_ELM_PLIST( t_3, 1, l_IsCustomFunction );
 t_4 = GC_IsList;
 CHECK_BOUND( t_4, "IsList" );
 SET_ELM_PLIST( t_3, 2, t_4 );
 t_4 = NewFunction( NameFunc[11], 2, NewPlistFromArgs(MakeImmString("func"), MakeImmString("args")), HdlrFunc11 );
 SET_ENVI_FUNC( t_4, STATE(CurrLVars) );
 t_5 = NewFunctionBody();
 SET_STARTLINE_BODY(t_5, 59);
 SET_ENDLINE_BODY(t_5, 59);
 SET_FILENAME_BODY(t_5, FileName);
 SET_BODY_FUNC(t_4, t_5);
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_3ARGS( t_1, t_2, t_3, t_4 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2, t_3, t_4 ) );
 }
 
 /* f := Objectify( NewType( NewFamily( "CustomFunctionFamily" ), IsCustomFunction and IsPositionalObjectRep ), [  ] ); */
 t_2 = GF_Objectify;
 t_4 = GF_NewType;
 t_6 = GF_NewFamily;
 t_7 = MakeString( "CustomFunctionFamily" );
 if ( TNUM_OBJ( t_6 ) == T_FUNCTION ) {
  t_5 = CALL_1ARGS( t_6, t_7 );
 }
 else {
  t_5 = DoOperation2Args( CallFuncListOper, t_6, NewPlistFromArgs( t_7 ) );
 }
 CHECK_FUNC_RESULT( t_5 );
 if ( l_IsCustomFunction == False ) {
  t_6 = l_IsCustomFunction;
 }
 else if ( l_IsCustomFunction == True ) {
  t_7 = GC_IsPositionalObjectRep;
  CHECK_BOUND( t_7, "IsPositionalObjectRep" );
  CHECK_BOOL( t_7 );
  t_6 = t_7;
 }
 else if (IS_FILTER( l_IsCustomFunction ) ) {
  t_8 = GC_IsPositionalObjectRep;
  CHECK_BOUND( t_8, "IsPositionalObjectRep" );
  t_6 = NewAndFilter( l_IsCustomFunction, t_8 );
 }
 else {
  RequireArgumentEx(0, l_IsCustomFunction, "<expr>",
  "must be 'true' or 'false' or a filter" );
 }
 if ( TNUM_OBJ( t_4 ) == T_FUNCTION ) {
  t_3 = CALL_2ARGS( t_4, t_5, t_6 );
 }
 else {
  t_3 = DoOperation2Args( CallFuncListOper, t_4, NewPlistFromArgs( t_5, t_6 ) );
 }
 CHECK_FUNC_RESULT( t_3 );
 t_4 = NEW_PLIST( T_PLIST, 0 );
 SET_LEN_PLIST( t_4, 0 );
 if ( TNUM_OBJ( t_2 ) == T_FUNCTION ) {
  t_1 = CALL_2ARGS( t_2, t_3, t_4 );
 }
 else {
  t_1 = DoOperation2Args( CallFuncListOper, t_2, NewPlistFromArgs( t_3, t_4 ) );
 }
 CHECK_FUNC_RESULT( t_1 );
 l_f = t_1;
 
 /* calls( f, [ 1, 2, 3 ], [  ] ); */
 t_1 = GF_calls;
 t_2 = NEW_PLIST( T_PLIST, 3 );
 SET_LEN_PLIST( t_2, 3 );
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_2, 2, INTOBJ_INT(2) );
 SET_ELM_PLIST( t_2, 3, INTOBJ_INT(3) );
 t_3 = NEW_PLIST( T_PLIST, 0 );
 SET_LEN_PLIST( t_3, 0 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_3ARGS( t_1, l_f, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( l_f, t_2, t_3 ) );
 }
 
 /* customSplat := f; */
 AssGVar( G_customSplat, l_f );
 
 /* global_calls( [ 1, 2, 3 ] ); */
 t_1 = GF_global__calls;
 t_2 = NEW_PLIST( T_PLIST, 3 );
 SET_LEN_PLIST( t_2, 3 );
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_2, 2, INTOBJ_INT(2) );
 SET_ELM_PLIST( t_2, 3, INTOBJ_INT(3) );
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

/* handler for function 1 */
static Obj  HdlrFunc1 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* lists := function ( x, e )
      Display( [ x... ] );
      Display( [ 0, x..., 4, e..., x... ] );
      Display( [ e... ] );
      Display( [ 0,, x...,, 4 ] );
      return;
  end; */
 t_1 = NewFunction( NameFunc[2], 2, NewPlistFromArgs(MakeImmString("x"), MakeImmString("e")), HdlrFunc2 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 1);
 SET_ENDLINE_BODY(t_2, 6);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_lists, t_1 );
 
 /* pack := function ( a... )
      return a;
  end; */
 t_1 = NewFunction( NameFunc[3], -1, NewPlistFromArgs(MakeImmString("a")), HdlrFunc3 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 9);
 SET_ENDLINE_BODY(t_2, 9);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_pack, t_1 );
 
 /* extend := function ( x )
      Append( x, [ 2, 3 ] );
      return x;
  end; */
 t_1 = NewFunction( NameFunc[4], 1, NewPlistFromArgs(MakeImmString("x")), HdlrFunc4 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 10);
 SET_ENDLINE_BODY(t_2, 10);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_extend, t_1 );
 
 /* tilde := function (  )
      Display( [ 1, ~... ] );
      Display( [ 1, extend( ~ )... ] );
      Display( [ 1, pack( ~... ) ] );
      Display( [ [ 1, 2 ], ~[1]..., [ 0, ~[1]... ] ] );
      Display( rec(
          a := [ pack( RecNames( ~ )... ) ] ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[5], 0, 0, HdlrFunc5 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 11);
 SET_ENDLINE_BODY(t_2, 17);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_tilde, t_1 );
 
 /* calls := function ( f, x, e )
      f( x... );
      f( 0, x..., 4, e... );
      Display( f( x... ) );
      Display( f( 0, x..., 4, e... ) );
      Display( f( e... ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[6], 3, NewPlistFromArgs(MakeImmString("f"), MakeImmString("x"), MakeImmString("e")), HdlrFunc6 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 19);
 SET_ENDLINE_BODY(t_2, 25);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_calls, t_1 );
 
 /* options := function ( f, x )
      f( x... : foo := Remove( x ) );
      Display( f( [ ValueOption( "foo" ) ]... : foo := 1 ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[7], 2, NewPlistFromArgs(MakeImmString("f"), MakeImmString("x")), HdlrFunc7 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 28);
 SET_ENDLINE_BODY(t_2, 31);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_options, t_1 );
 
 /* customSplat := fail; */
 t_1 = GC_fail;
 CHECK_BOUND( t_1, "fail" );
 AssGVar( G_customSplat, t_1 );
 
 /* global_calls := function ( x )
      customSplat( x... );
      Display( customSplat( x... ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[8], 1, NewPlistFromArgs(MakeImmString("x")), HdlrFunc8 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 35);
 SET_ENDLINE_BODY(t_2, 38);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_global__calls, t_1 );
 
 /* runtest := function (  )
      local f, IsCustomFunction;
      BreakOnError := false;
      lists( [ 1, 2, 3 ], [  ] );
      lists( "abc", "" );
      CALL_WITH_CATCH( lists, [ 1, [  ] ] );
      tilde(  );
      f := function ( a... )
            Print( a, "\n" );
            return a;
        end;
      calls( f, [ 1, 2, 3 ], [  ] );
      calls( f, [ 1 .. 3 ], "" );
      CALL_WITH_CATCH( calls, [ f, rec(
               ), [  ] ] );
      CALL_WITH_CATCH( calls, [ f, [ 1,, 3 ], [  ] ] );
      options( f, [ 1, 2 ] );
      IsCustomFunction := NewCategory( "IsCustomFunction", IsFunction );
      InstallMethod( CallFuncList, [ IsCustomFunction, IsList ], function ( func, args )
            return args;
        end );
      f := Objectify( NewType( NewFamily( "CustomFunctionFamily" ), IsCustomFunction and IsPositionalObjectRep ), [  ] );
      calls( f, [ 1, 2, 3 ], [  ] );
      customSplat := f;
      global_calls( [ 1, 2, 3 ] );
      return;
  end; */
 t_1 = NewFunction( NameFunc[9], 0, 0, HdlrFunc9 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 40);
 SET_ENDLINE_BODY(t_2, 65);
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
 G_PushOptions = GVarName( "PushOptions" );
 G_PopOptions = GVarName( "PopOptions" );
 G_fail = GVarName( "fail" );
 G_Print = GVarName( "Print" );
 G_CALL__WITH__CATCH = GVarName( "CALL_WITH_CATCH" );
 G_lists = GVarName( "lists" );
 G_Display = GVarName( "Display" );
 G_pack = GVarName( "pack" );
 G_extend = GVarName( "extend" );
 G_Append = GVarName( "Append" );
 G_tilde = GVarName( "tilde" );
 G_RecNames = GVarName( "RecNames" );
 G_calls = GVarName( "calls" );
 G_options = GVarName( "options" );
 G_Remove = GVarName( "Remove" );
 G_ValueOption = GVarName( "ValueOption" );
 G_customSplat = GVarName( "customSplat" );
 G_global__calls = GVarName( "global_calls" );
 G_runtest = GVarName( "runtest" );
 G_BreakOnError = GVarName( "BreakOnError" );
 G_NewCategory = GVarName( "NewCategory" );
 G_IsFunction = GVarName( "IsFunction" );
 G_InstallMethod = GVarName( "InstallMethod" );
 G_CallFuncList = GVarName( "CallFuncList" );
 G_IsList = GVarName( "IsList" );
 G_Objectify = GVarName( "Objectify" );
 G_NewType = GVarName( "NewType" );
 G_NewFamily = GVarName( "NewFamily" );
 G_IsPositionalObjectRep = GVarName( "IsPositionalObjectRep" );
 
 /* record names used in handlers */
 R_a = RNamName( "a" );
 R_foo = RNamName( "foo" );
 
 /* information for the functions */
 NameFunc[1] = 0;
 NameFunc[2] = 0;
 NameFunc[3] = 0;
 NameFunc[4] = 0;
 NameFunc[5] = 0;
 NameFunc[6] = 0;
 NameFunc[7] = 0;
 NameFunc[8] = 0;
 NameFunc[9] = 0;
 NameFunc[10] = 0;
 NameFunc[11] = 0;
 
 return 0;
 
}


/* 'InitKernel' sets up data structures, fopies, copies, handlers */
static Int InitKernel ( StructInitInfo * module )
{
 
 /* global variables used in handlers */
 InitFopyGVar( "PushOptions", &GF_PushOptions );
 InitFopyGVar( "PopOptions", &GF_PopOptions );
 InitCopyGVar( "fail", &GC_fail );
 InitFopyGVar( "Print", &GF_Print );
 InitFopyGVar( "CALL_WITH_CATCH", &GF_CALL__WITH__CATCH );
 InitCopyGVar( "lists", &GC_lists );
 InitFopyGVar( "lists", &GF_lists );
 InitFopyGVar( "Display", &GF_Display );
 InitCopyGVar( "pack", &GC_pack );
 InitFopyGVar( "extend", &GF_extend );
 InitFopyGVar( "Append", &GF_Append );
 InitFopyGVar( "tilde", &GF_tilde );
 InitFopyGVar( "RecNames", &GF_RecNames );
 InitCopyGVar( "calls", &GC_calls );
 InitFopyGVar( "calls", &GF_calls );
 InitFopyGVar( "options", &GF_options );
 InitFopyGVar( "Remove", &GF_Remove );
 InitFopyGVar( "ValueOption", &GF_ValueOption );
 InitCopyGVar( "customSplat", &GC_customSplat );
 InitFopyGVar( "global_calls", &GF_global__calls );
 InitFopyGVar( "NewCategory", &GF_NewCategory );
 InitCopyGVar( "IsFunction", &GC_IsFunction );
 InitFopyGVar( "InstallMethod", &GF_InstallMethod );
 InitCopyGVar( "CallFuncList", &GC_CallFuncList );
 InitCopyGVar( "IsList", &GC_IsList );
 InitFopyGVar( "Objectify", &GF_Objectify );
 InitFopyGVar( "NewType", &GF_NewType );
 InitFopyGVar( "NewFamily", &GF_NewFamily );
 InitCopyGVar( "IsPositionalObjectRep", &GC_IsPositionalObjectRep );
 
 /* information for the functions */
 InitGlobalBag( &FileName, "splat.g:FileName("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc1, "splat.g:HdlrFunc1("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[1]), "splat.g:NameFunc[1]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc2, "splat.g:HdlrFunc2("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[2]), "splat.g:NameFunc[2]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc3, "splat.g:HdlrFunc3("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[3]), "splat.g:NameFunc[3]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc4, "splat.g:HdlrFunc4("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[4]), "splat.g:NameFunc[4]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc5, "splat.g:HdlrFunc5("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[5]), "splat.g:NameFunc[5]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc6, "splat.g:HdlrFunc6("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[6]), "splat.g:NameFunc[6]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc7, "splat.g:HdlrFunc7("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[7]), "splat.g:NameFunc[7]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc8, "splat.g:HdlrFunc8("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[8]), "splat.g:NameFunc[8]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc9, "splat.g:HdlrFunc9("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[9]), "splat.g:NameFunc[9]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc10, "splat.g:HdlrFunc10("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[10]), "splat.g:NameFunc[10]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc11, "splat.g:HdlrFunc11("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[11]), "splat.g:NameFunc[11]("FILE_CRC")" );
 
 return 0;
 
}

/* 'InitLibrary' sets up gvars, rnams, functions */
static Int InitLibrary ( StructInitInfo * module )
{
 Obj func1;
 Obj body1;
 
 /* Complete Copy/Fopy registration */
 UpdateCopyFopyInfo();
 FileName = MakeImmString( "splat.g" );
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
 .name        = "splat.g",
 .crc         = 132208961,
 .initKernel  = InitKernel,
 .initLibrary = InitLibrary,
 .postRestore = PostRestore,
};

StructInitInfo * Init__Dynamic ( void )
{
 return &module;
}

/* compiled code ends here */
