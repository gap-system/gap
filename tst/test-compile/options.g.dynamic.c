/* C file produced by GAC */
#include "compiled.h"
#define FILE_CRC  "8444401"

/* global variables used in handlers */
static GVar G_PushOptions;
static Obj  GF_PushOptions;
static GVar G_PopOptions;
static Obj  GF_PopOptions;
static GVar G_Print;
static Obj  GC_Print;
static GVar G_pack;
static Obj  GC_pack;
static GVar G_test__args;
static Obj  GC_test__args;
static GVar G_Remove;
static Obj  GC_Remove;
static GVar G_test__visible;
static Obj  GC_test__visible;
static GVar G_ValueOption;
static Obj  GC_ValueOption;
static GVar G_test__proc;
static Obj  GC_test__proc;
static GVar G_test__outer;
static Obj  GC_test__outer;
static GVar G_runtest;
static GVar G_Display;
static Obj  GC_Display;

/* record names used in handlers */
static RNam R_foo;

/* information for the functions */
static Obj  NameFunc[8];
static Obj FileName;

/* handler for function 2 */
static Obj  HdlrFunc2 (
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

/* handler for function 3 */
static Obj  HdlrFunc3 (
 Obj  self,
 Obj  a_x )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Obj t_6 = 0;
 Obj t_7 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return pack( Length( x ) : foo := Remove( x ) ); */
 t_2 = GC_pack;
 CHECK_BOUND( t_2, "pack" );
 C_LEN_LIST_FPL( t_3, a_x )
 t_4 = NEW_PREC( 1 );
 t_5 = (Obj)R_foo;
 t_7 = GC_Remove;
 CHECK_BOUND( t_7, "Remove" );
 if ( TNUM_OBJ( t_7 ) == T_FUNCTION ) {
  t_6 = CALL_1ARGS( t_7, a_x );
 }
 else {
  t_6 = DoOperation2Args( CallFuncListOper, t_7, NewPlistFromArgs( a_x ) );
 }
 CHECK_FUNC_RESULT( t_6 );
 AssPRec( t_4, (UInt)t_5, t_6 );
 SortPRecRNam( t_4 );
 CALL_1ARGS( GF_PushOptions, t_4 );
 if ( TNUM_OBJ( t_2 ) == T_FUNCTION ) {
  t_1 = CALL_1ARGS( t_2, t_3 );
 }
 else {
  t_1 = DoOperation2Args( CallFuncListOper, t_2, NewPlistFromArgs( t_3 ) );
 }
 CHECK_FUNC_RESULT( t_1 );
 CALL_0ARGS( GF_PopOptions );
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
}

/* handler for function 4 */
static Obj  HdlrFunc4 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return pack( ValueOption( "foo" ) : foo := 1 ); */
 t_2 = GC_pack;
 CHECK_BOUND( t_2, "pack" );
 t_4 = GC_ValueOption;
 CHECK_BOUND( t_4, "ValueOption" );
 t_5 = MakeString( "foo" );
 if ( TNUM_OBJ( t_4 ) == T_FUNCTION ) {
  t_3 = CALL_1ARGS( t_4, t_5 );
 }
 else {
  t_3 = DoOperation2Args( CallFuncListOper, t_4, NewPlistFromArgs( t_5 ) );
 }
 CHECK_FUNC_RESULT( t_3 );
 t_4 = NEW_PREC( 1 );
 t_5 = (Obj)R_foo;
 AssPRec( t_4, (UInt)t_5, INTOBJ_INT(1) );
 SortPRecRNam( t_4 );
 CALL_1ARGS( GF_PushOptions, t_4 );
 if ( TNUM_OBJ( t_2 ) == T_FUNCTION ) {
  t_1 = CALL_1ARGS( t_2, t_3 );
 }
 else {
  t_1 = DoOperation2Args( CallFuncListOper, t_2, NewPlistFromArgs( t_3 ) );
 }
 CHECK_FUNC_RESULT( t_1 );
 CALL_0ARGS( GF_PopOptions );
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
}

/* handler for function 5 */
static Obj  HdlrFunc5 (
 Obj  self,
 Obj  a_x )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Obj t_6 = 0;
 Obj t_7 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Print( Length( x ), "\n" ); */
 t_1 = GC_Print;
 CHECK_BOUND( t_1, "Print" );
 C_LEN_LIST_FPL( t_2, a_x )
 t_3 = MakeString( "\n" );
 t_4 = NEW_PREC( 1 );
 t_5 = (Obj)R_foo;
 t_7 = GC_Remove;
 CHECK_BOUND( t_7, "Remove" );
 if ( TNUM_OBJ( t_7 ) == T_FUNCTION ) {
  t_6 = CALL_1ARGS( t_7, a_x );
 }
 else {
  t_6 = DoOperation2Args( CallFuncListOper, t_7, NewPlistFromArgs( a_x ) );
 }
 CHECK_FUNC_RESULT( t_6 );
 AssPRec( t_4, (UInt)t_5, t_6 );
 SortPRecRNam( t_4 );
 CALL_1ARGS( GF_PushOptions, t_4 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_2ARGS( t_1, t_2, t_3 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2, t_3 ) );
 }
 CALL_0ARGS( GF_PopOptions );
 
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
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return [ pack( ValueOption( "foo" ) : foo := 2 ), ValueOption( "foo" ) ]; */
 t_1 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_1, 2 );
 t_3 = GC_pack;
 CHECK_BOUND( t_3, "pack" );
 t_5 = GC_ValueOption;
 CHECK_BOUND( t_5, "ValueOption" );
 t_6 = MakeString( "foo" );
 if ( TNUM_OBJ( t_5 ) == T_FUNCTION ) {
  t_4 = CALL_1ARGS( t_5, t_6 );
 }
 else {
  t_4 = DoOperation2Args( CallFuncListOper, t_5, NewPlistFromArgs( t_6 ) );
 }
 CHECK_FUNC_RESULT( t_4 );
 t_5 = NEW_PREC( 1 );
 t_6 = (Obj)R_foo;
 AssPRec( t_5, (UInt)t_6, INTOBJ_INT(2) );
 SortPRecRNam( t_5 );
 CALL_1ARGS( GF_PushOptions, t_5 );
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_1ARGS( t_3, t_4 );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( t_4 ) );
 }
 CHECK_FUNC_RESULT( t_2 );
 CALL_0ARGS( GF_PopOptions );
 SET_ELM_PLIST( t_1, 1, t_2 );
 t_3 = GC_ValueOption;
 CHECK_BOUND( t_3, "ValueOption" );
 t_4 = MakeString( "foo" );
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_1ARGS( t_3, t_4 );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( t_4 ) );
 }
 CHECK_FUNC_RESULT( t_2 );
 SET_ELM_PLIST( t_1, 2, t_2 );
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
}

/* handler for function 7 */
static Obj  HdlrFunc7 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Obj t_5 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Display( test_args( [ 1, 2 ] ) ); */
 t_1 = GC_Display;
 CHECK_BOUND( t_1, "Display" );
 t_3 = GC_test__args;
 CHECK_BOUND( t_3, "test_args" );
 t_4 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_4, 2 );
 SET_ELM_PLIST( t_4, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_4, 2, INTOBJ_INT(2) );
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_1ARGS( t_3, t_4 );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( t_4 ) );
 }
 CHECK_FUNC_RESULT( t_2 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( test_visible(  ) ); */
 t_1 = GC_Display;
 CHECK_BOUND( t_1, "Display" );
 t_3 = GC_test__visible;
 CHECK_BOUND( t_3, "test_visible" );
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_0ARGS( t_3 );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( ) );
 }
 CHECK_FUNC_RESULT( t_2 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( ValueOption( "foo" ) ); */
 t_1 = GC_Display;
 CHECK_BOUND( t_1, "Display" );
 t_3 = GC_ValueOption;
 CHECK_BOUND( t_3, "ValueOption" );
 t_4 = MakeString( "foo" );
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_1ARGS( t_3, t_4 );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( t_4 ) );
 }
 CHECK_FUNC_RESULT( t_2 );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* test_proc( [ 1, 2 ] ); */
 t_1 = GC_test__proc;
 CHECK_BOUND( t_1, "test_proc" );
 t_2 = NEW_PLIST( T_PLIST, 2 );
 SET_LEN_PLIST( t_2, 2 );
 SET_ELM_PLIST( t_2, 1, INTOBJ_INT(1) );
 SET_ELM_PLIST( t_2, 2, INTOBJ_INT(2) );
 if ( TNUM_OBJ( t_1 ) == T_FUNCTION ) {
  CALL_1ARGS( t_1, t_2 );
 }
 else {
  DoOperation2Args( CallFuncListOper, t_1, NewPlistFromArgs( t_2 ) );
 }
 
 /* Display( test_outer(  : foo := 1 ) ); */
 t_1 = GC_Display;
 CHECK_BOUND( t_1, "Display" );
 t_3 = GC_test__outer;
 CHECK_BOUND( t_3, "test_outer" );
 t_4 = NEW_PREC( 1 );
 t_5 = (Obj)R_foo;
 AssPRec( t_4, (UInt)t_5, INTOBJ_INT(1) );
 SortPRecRNam( t_4 );
 CALL_1ARGS( GF_PushOptions, t_4 );
 if ( TNUM_OBJ( t_3 ) == T_FUNCTION ) {
  t_2 = CALL_0ARGS( t_3 );
 }
 else {
  t_2 = DoOperation2Args( CallFuncListOper, t_3, NewPlistFromArgs( ) );
 }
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

/* handler for function 1 */
static Obj  HdlrFunc1 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* pack := function ( a... )
      return a;
  end; */
 t_1 = NewFunction( NameFunc[2], -1, NewPlistFromArgs(MakeImmString("a")), HdlrFunc2 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 4);
 SET_ENDLINE_BODY(t_2, 4);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_pack, t_1 );
 
 /* test_args := function ( x )
      return pack( Length( x ) : foo := Remove( x ) );
  end; */
 t_1 = NewFunction( NameFunc[3], 1, NewPlistFromArgs(MakeImmString("x")), HdlrFunc3 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 7);
 SET_ENDLINE_BODY(t_2, 9);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__args, t_1 );
 
 /* test_visible := function (  )
      return pack( ValueOption( "foo" ) : foo := 1 );
  end; */
 t_1 = NewFunction( NameFunc[4], 0, 0, HdlrFunc4 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 12);
 SET_ENDLINE_BODY(t_2, 14);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__visible, t_1 );
 
 /* test_proc := function ( x )
      Print( Length( x ), "\n" : foo := Remove( x ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[5], 1, NewPlistFromArgs(MakeImmString("x")), HdlrFunc5 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 16);
 SET_ENDLINE_BODY(t_2, 18);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__proc, t_1 );
 
 /* test_outer := function (  )
      return [ pack( ValueOption( "foo" ) : foo := 2 ), ValueOption( "foo" ) ];
  end; */
 t_1 = NewFunction( NameFunc[6], 0, 0, HdlrFunc6 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 21);
 SET_ENDLINE_BODY(t_2, 23);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_test__outer, t_1 );
 
 /* runtest := function (  )
      Display( test_args( [ 1, 2 ] ) );
      Display( test_visible(  ) );
      Display( ValueOption( "foo" ) );
      test_proc( [ 1, 2 ] );
      Display( test_outer(  : foo := 1 ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[7], 0, 0, HdlrFunc7 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 25);
 SET_ENDLINE_BODY(t_2, 31);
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
 G_Print = GVarName( "Print" );
 G_pack = GVarName( "pack" );
 G_test__args = GVarName( "test_args" );
 G_Remove = GVarName( "Remove" );
 G_test__visible = GVarName( "test_visible" );
 G_ValueOption = GVarName( "ValueOption" );
 G_test__proc = GVarName( "test_proc" );
 G_test__outer = GVarName( "test_outer" );
 G_runtest = GVarName( "runtest" );
 G_Display = GVarName( "Display" );
 
 /* record names used in handlers */
 R_foo = RNamName( "foo" );
 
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
 InitFopyGVar( "PushOptions", &GF_PushOptions );
 InitFopyGVar( "PopOptions", &GF_PopOptions );
 InitCopyGVar( "Print", &GC_Print );
 InitCopyGVar( "pack", &GC_pack );
 InitCopyGVar( "test_args", &GC_test__args );
 InitCopyGVar( "Remove", &GC_Remove );
 InitCopyGVar( "test_visible", &GC_test__visible );
 InitCopyGVar( "ValueOption", &GC_ValueOption );
 InitCopyGVar( "test_proc", &GC_test__proc );
 InitCopyGVar( "test_outer", &GC_test__outer );
 InitCopyGVar( "Display", &GC_Display );
 
 /* information for the functions */
 InitGlobalBag( &FileName, "options.g:FileName("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc1, "options.g:HdlrFunc1("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[1]), "options.g:NameFunc[1]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc2, "options.g:HdlrFunc2("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[2]), "options.g:NameFunc[2]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc3, "options.g:HdlrFunc3("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[3]), "options.g:NameFunc[3]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc4, "options.g:HdlrFunc4("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[4]), "options.g:NameFunc[4]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc5, "options.g:HdlrFunc5("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[5]), "options.g:NameFunc[5]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc6, "options.g:HdlrFunc6("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[6]), "options.g:NameFunc[6]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc7, "options.g:HdlrFunc7("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[7]), "options.g:NameFunc[7]("FILE_CRC")" );
 
 return 0;
 
}

/* 'InitLibrary' sets up gvars, rnams, functions */
static Int InitLibrary ( StructInitInfo * module )
{
 Obj func1;
 Obj body1;
 
 /* Complete Copy/Fopy registration */
 UpdateCopyFopyInfo();
 FileName = MakeImmString( "options.g" );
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
 .name        = "options.g",
 .crc         = 8444401,
 .initKernel  = InitKernel,
 .initLibrary = InitLibrary,
 .postRestore = PostRestore,
};

StructInitInfo * Init__Dynamic ( void )
{
 return &module;
}

/* compiled code ends here */
