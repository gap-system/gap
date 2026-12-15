/* C file produced by GAC */
#include "compiled.h"
#define FILE_CRC  "-97902513"

/* global variables used in handlers */
static GVar G_PushOptions;
static Obj  GF_PushOptions;
static GVar G_PopOptions;
static Obj  GF_PopOptions;
static GVar G_readFoo;
static Obj  GC_readFoo;
static GVar G_ValueOption;
static Obj  GC_ValueOption;
static GVar G_recName;
static Obj  GC_recName;
static GVar G_recNameVar;
static Obj  GC_recNameVar;
static GVar G_optName;
static Obj  GC_optName;
static GVar G_runtest;
static GVar G_Display;
static Obj  GC_Display;

/* record names used in handlers */
static RNam R_bar;

/* information for the functions */
static Obj  NameFunc[7];
static Obj FileName;

/* handler for function 2 */
static Obj  HdlrFunc2 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return ValueOption( "foo" ); */
 t_2 = GC_ValueOption;
 CHECK_BOUND( t_2, "ValueOption" );
 t_3 = MakeString( "foo" );
 if ( TNUM_OBJ( t_2 ) == T_FUNCTION ) {
  t_1 = CALL_1ARGS( t_2, t_3 );
 }
 else {
  t_1 = DoOperation2Args( CallFuncListOper, t_2, NewPlistFromArgs( t_3 ) );
 }
 CHECK_FUNC_RESULT( t_1 );
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
}

/* handler for function 3 */
static Obj  HdlrFunc3 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return rec(
     ("foo") := 42,
    bar := 1 ); */
 t_1 = NEW_PREC( 2 );
 t_3 = MakeString( "foo" );
 t_2 = (Obj)RNamObj( t_3 );
 AssPRec( t_1, (UInt)t_2, INTOBJ_INT(42) );
 t_2 = (Obj)R_bar;
 AssPRec( t_1, (UInt)t_2, INTOBJ_INT(1) );
 SortPRecRNam( t_1 );
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
}

/* handler for function 4 */
static Obj  HdlrFunc4 (
 Obj  self,
 Obj  a_name )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return rec(
     (name) := 42,
    bar := 1 ); */
 t_1 = NEW_PREC( 2 );
 t_2 = (Obj)RNamObj( a_name );
 AssPRec( t_1, (UInt)t_2, INTOBJ_INT(42) );
 t_2 = (Obj)R_bar;
 AssPRec( t_1, (UInt)t_2, INTOBJ_INT(1) );
 SortPRecRNam( t_1 );
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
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
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* return readFoo(  :  ("foo") := 42 ); */
 t_2 = GC_readFoo;
 CHECK_BOUND( t_2, "readFoo" );
 t_3 = NEW_PREC( 1 );
 t_5 = MakeString( "foo" );
 t_4 = (Obj)RNamObj( t_5 );
 AssPRec( t_3, (UInt)t_4, INTOBJ_INT(42) );
 SortPRecRNam( t_3 );
 CALL_1ARGS( GF_PushOptions, t_3 );
 if ( TNUM_OBJ( t_2 ) == T_FUNCTION ) {
  t_1 = CALL_0ARGS( t_2 );
 }
 else {
  t_1 = DoOperation2Args( CallFuncListOper, t_2, NewPlistFromArgs( ) );
 }
 CHECK_FUNC_RESULT( t_1 );
 CALL_0ARGS( GF_PopOptions );
 SWITCH_TO_OLD_FRAME(oldFrame);
 return t_1;
}

/* handler for function 6 */
static Obj  HdlrFunc6 (
 Obj  self )
{
 Obj t_1 = 0;
 Obj t_2 = 0;
 Obj t_3 = 0;
 Obj t_4 = 0;
 Bag oldFrame;
 
 /* allocate new stack frame */
 SWITCH_TO_NEW_FRAME(self,0,0,oldFrame);
 
 /* Display( recName(  ) ); */
 t_1 = GC_Display;
 CHECK_BOUND( t_1, "Display" );
 t_3 = GC_recName;
 CHECK_BOUND( t_3, "recName" );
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
 
 /* Display( recNameVar( "foo" ) ); */
 t_1 = GC_Display;
 CHECK_BOUND( t_1, "Display" );
 t_3 = GC_recNameVar;
 CHECK_BOUND( t_3, "recNameVar" );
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
 
 /* Display( optName(  ) ); */
 t_1 = GC_Display;
 CHECK_BOUND( t_1, "Display" );
 t_3 = GC_optName;
 CHECK_BOUND( t_3, "optName" );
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
 
 /* readFoo := function (  )
      return ValueOption( "foo" );
  end; */
 t_1 = NewFunction( NameFunc[2], 0, 0, HdlrFunc2 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 2);
 SET_ENDLINE_BODY(t_2, 2);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_readFoo, t_1 );
 
 /* recName := function (  )
      return rec(
           ("foo") := 42,
          bar := 1 );
  end; */
 t_1 = NewFunction( NameFunc[3], 0, 0, HdlrFunc3 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 3);
 SET_ENDLINE_BODY(t_2, 3);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_recName, t_1 );
 
 /* recNameVar := function ( name )
      return rec(
           (name) := 42,
          bar := 1 );
  end; */
 t_1 = NewFunction( NameFunc[4], 1, NewPlistFromArgs(MakeImmString("name")), HdlrFunc4 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 4);
 SET_ENDLINE_BODY(t_2, 4);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_recNameVar, t_1 );
 
 /* optName := function (  )
      return readFoo(  :  ("foo") := 42 );
  end; */
 t_1 = NewFunction( NameFunc[5], 0, 0, HdlrFunc5 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 5);
 SET_ENDLINE_BODY(t_2, 5);
 SET_FILENAME_BODY(t_2, FileName);
 SET_BODY_FUNC(t_1, t_2);
 AssGVar( G_optName, t_1 );
 
 /* runtest := function (  )
      Display( recName(  ) );
      Display( recNameVar( "foo" ) );
      Display( optName(  ) );
      return;
  end; */
 t_1 = NewFunction( NameFunc[6], 0, 0, HdlrFunc6 );
 SET_ENVI_FUNC( t_1, STATE(CurrLVars) );
 t_2 = NewFunctionBody();
 SET_STARTLINE_BODY(t_2, 7);
 SET_ENDLINE_BODY(t_2, 11);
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
 G_readFoo = GVarName( "readFoo" );
 G_ValueOption = GVarName( "ValueOption" );
 G_recName = GVarName( "recName" );
 G_recNameVar = GVarName( "recNameVar" );
 G_optName = GVarName( "optName" );
 G_runtest = GVarName( "runtest" );
 G_Display = GVarName( "Display" );
 
 /* record names used in handlers */
 R_bar = RNamName( "bar" );
 
 /* information for the functions */
 NameFunc[1] = 0;
 NameFunc[2] = 0;
 NameFunc[3] = 0;
 NameFunc[4] = 0;
 NameFunc[5] = 0;
 NameFunc[6] = 0;
 
 return 0;
 
}


/* 'InitKernel' sets up data structures, fopies, copies, handlers */
static Int InitKernel ( StructInitInfo * module )
{
 
 /* global variables used in handlers */
 InitFopyGVar( "PushOptions", &GF_PushOptions );
 InitFopyGVar( "PopOptions", &GF_PopOptions );
 InitCopyGVar( "readFoo", &GC_readFoo );
 InitCopyGVar( "ValueOption", &GC_ValueOption );
 InitCopyGVar( "recName", &GC_recName );
 InitCopyGVar( "recNameVar", &GC_recNameVar );
 InitCopyGVar( "optName", &GC_optName );
 InitCopyGVar( "Display", &GC_Display );
 
 /* information for the functions */
 InitGlobalBag( &FileName, "rnam.g:FileName("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc1, "rnam.g:HdlrFunc1("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[1]), "rnam.g:NameFunc[1]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc2, "rnam.g:HdlrFunc2("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[2]), "rnam.g:NameFunc[2]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc3, "rnam.g:HdlrFunc3("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[3]), "rnam.g:NameFunc[3]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc4, "rnam.g:HdlrFunc4("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[4]), "rnam.g:NameFunc[4]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc5, "rnam.g:HdlrFunc5("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[5]), "rnam.g:NameFunc[5]("FILE_CRC")" );
 InitHandlerFunc( HdlrFunc6, "rnam.g:HdlrFunc6("FILE_CRC")" );
 InitGlobalBag( &(NameFunc[6]), "rnam.g:NameFunc[6]("FILE_CRC")" );
 
 return 0;
 
}

/* 'InitLibrary' sets up gvars, rnams, functions */
static Int InitLibrary ( StructInitInfo * module )
{
 Obj func1;
 Obj body1;
 
 /* Complete Copy/Fopy registration */
 UpdateCopyFopyInfo();
 FileName = MakeImmString( "rnam.g" );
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
 .name        = "rnam.g",
 .crc         = -97902513,
 .initKernel  = InitKernel,
 .initLibrary = InitLibrary,
 .postRestore = PostRestore,
};

StructInitInfo * Init__Dynamic ( void )
{
 return &module;
}

/* compiled code ends here */
