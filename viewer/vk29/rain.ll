
source_filename = "ark_rain_Vertex"
target datalayout = "e-p:64:64:64-i1:8:8-i8:8:8-i16:16:16-i32:32:32-i64:64:64-f32:32:32-f64:64:64-v16:16:16-v24:32:32-v32:32:32-v48:64:64-v64:64:64-v96:128:128-v128:128:128-v192:256:256-v256:256:256-v512:512:512-v1024:1024:1024-n8:16:32"
target triple = "air64-apple-xros2.1.0-simulator"

%struct.ark_rain_Uniforms = type <{ float, [12 x i8], %"struct.metal::matrix.113", <4 x float>, <4 x float>, <4 x float>, <4 x float>, float, float, [8 x i8], <4 x float>, <3 x float>, <3 x float>, float, float, float, float, float, [4 x i8], <2 x float>, float, float, i32, [4 x i8] }>
%"struct.metal::matrix.113" = type { [4 x <4 x float>] }
%struct.RuntimeFunctionConstants.118 = type { i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64, i64 }
%struct.ark_re_global_constants.112 = type { <3 x float>, float, [12 x i8] }
%struct.ark_re_view_constants.114 = type <{ [2 x %"struct.metal::matrix.113"], [2 x <3 x float>], i32, i32, [8 x i8] }>
%struct.ark_re_instance_constants.116 = type { %"struct.metal::matrix.113", %"struct.metal::matrix.0.115" }
%"struct.metal::matrix.0.115" = type { [3 x <3 x float>] }

@__metal_implicit_fc_pred_0 = internal addrspace(2) global i8 0, align 1
@_ZL22krainUseColorAttribute = internal unnamed_addr addrspace(2) global i8 0, align 1
@_Z21rainUseColorAttribute.MTL_FC_INIT_123_b = internal addrspace(2) externally_initialized constant i8 undef, section "air.fc_initializer", align 1
@_ZL24krainDirectionedLighting = internal unnamed_addr addrspace(2) global i8 0, align 1
@_Z23rainDirectionedLighting.MTL_FC_INIT_122_b = internal addrspace(2) externally_initialized constant i8 undef, section "air.fc_initializer", align 1
@_ZL13krain2Enabled = internal unnamed_addr addrspace(2) global i8 0, align 1
@_Z12rain2Enabled.MTL_FC_INIT_121_b = internal addrspace(2) externally_initialized constant i8 undef, section "air.fc_initializer", align 1
@_ZL12krainEnabled = internal unnamed_addr addrspace(2) global i8 0, align 1
@_Z11rainEnabled.MTL_FC_INIT_120_b = internal addrspace(2) externally_initialized constant i8 undef, section "air.fc_initializer", align 1
@_ZL18ktimeOfDay_ternary = internal unnamed_addr addrspace(2) global i32 0, align 4
@_Z17timeOfDay_ternary.MTL_FC_INIT_13_i = internal addrspace(2) externally_initialized constant i32 undef, section "air.fc_initializer", align 4
@_ZL31kEnableRuntimeFunctionConstants = internal unnamed_addr addrspace(2) global i8 0, align 1
@_Z30EnableRuntimeFunctionConstants.MTL_FC_INIT_0_b = internal addrspace(2) externally_initialized constant i8 undef, section "air.fc_initializer", align 1
@llvm.global_ctors = appending global [1 x { i32, void ()*, i8* }] [{ i32, void ()*, i8* } { i32 65535, void ()* @_GLOBAL__sub_I_ark_rain.metal, i8* null }]
@llvm.compiler.used = appending global [1 x i8*] [i8* addrspacecast (i8 addrspace(2)* @__metal_implicit_fc_pred_0 to i8*)], section "llvm.metadata"

; Function Attrs: mustprogress nofree nosync nounwind willreturn
define internal void @_GLOBAL__sub_I_ark_rain.metal() #0 section "air.static_init" {
  %1 = load i8, i8 addrspace(2)* @_Z30EnableRuntimeFunctionConstants.MTL_FC_INIT_0_b, align 1, !tbaa !44, !range !48
  %2 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z30EnableRuntimeFunctionConstants.MTL_FC_INIT_0_b) #3
  %3 = icmp ne i8 %1, 0
  %4 = select i1 %2, i1 %3, i1 false
  %5 = zext i1 %4 to i8
  store i8 %5, i8 addrspace(2)* @_ZL31kEnableRuntimeFunctionConstants, align 1, !tbaa !44
  %6 = load i32, i32 addrspace(2)* @_Z17timeOfDay_ternary.MTL_FC_INIT_13_i, align 4, !tbaa !49
  %7 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture bitcast (i32 addrspace(2)* @_Z17timeOfDay_ternary.MTL_FC_INIT_13_i to i8 addrspace(2)*)) #3
  %8 = select i1 %7, i32 %6, i32 0
  store i32 %8, i32 addrspace(2)* @_ZL18ktimeOfDay_ternary, align 4, !tbaa !49
  %9 = load i8, i8 addrspace(2)* @_Z11rainEnabled.MTL_FC_INIT_120_b, align 1, !tbaa !44, !range !48
  %10 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z11rainEnabled.MTL_FC_INIT_120_b) #3
  %11 = icmp ne i8 %9, 0
  %12 = select i1 %10, i1 %11, i1 false
  %13 = zext i1 %12 to i8
  store i8 %13, i8 addrspace(2)* @_ZL12krainEnabled, align 1, !tbaa !44
  %14 = load i8, i8 addrspace(2)* @_Z12rain2Enabled.MTL_FC_INIT_121_b, align 1, !tbaa !44, !range !48
  %15 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z12rain2Enabled.MTL_FC_INIT_121_b) #3
  %16 = icmp ne i8 %14, 0
  %17 = select i1 %15, i1 %16, i1 false
  %18 = zext i1 %17 to i8
  store i8 %18, i8 addrspace(2)* @_ZL13krain2Enabled, align 1, !tbaa !44
  %19 = load i8, i8 addrspace(2)* @_Z23rainDirectionedLighting.MTL_FC_INIT_122_b, align 1, !tbaa !44, !range !48
  %20 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z23rainDirectionedLighting.MTL_FC_INIT_122_b) #3
  %21 = icmp ne i8 %19, 0
  %22 = select i1 %20, i1 %21, i1 false
  %23 = zext i1 %22 to i8
  store i8 %23, i8 addrspace(2)* @_ZL24krainDirectionedLighting, align 1, !tbaa !44
  %24 = load i8, i8 addrspace(2)* @_Z21rainUseColorAttribute.MTL_FC_INIT_123_b, align 1, !tbaa !44, !range !48
  %25 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z21rainUseColorAttribute.MTL_FC_INIT_123_b) #3
  %26 = icmp ne i8 %24, 0
  %27 = select i1 %25, i1 %26, i1 false
  %28 = zext i1 %27 to i8
  store i8 %28, i8 addrspace(2)* @_ZL22krainUseColorAttribute, align 1, !tbaa !44
  %29 = tail call i8 @air.normalize_function_constant_predicate.i8(i8 %1) #3
  store i8 %29, i8 addrspace(2)* @__metal_implicit_fc_pred_0, align 1
  ret void
}

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare i8 @air.normalize_function_constant_predicate.i8(i8) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readonly willreturn
define <{ <4 x float>, half, half, half }> @ark_rain_Vertex(<3 x float> %0, <3 x float> %1, <4 x float> %2, %struct.ark_rain_Uniforms addrspace(2)* nocapture noundef readonly align 16 dereferenceable(252) "air-buffer-no-alias" %3, i32 noundef %4, i16 noundef %5, %struct.RuntimeFunctionConstants.118 addrspace(2)* nocapture noundef readonly align 8 dereferenceable(1224) "air-buffer-no-alias" %6, %struct.ark_re_global_constants.112 addrspace(2)* dereferenceable(32) "air-buffer-no-alias" %7, %struct.ark_re_view_constants.114 addrspace(2)* dereferenceable(176) "air-buffer-no-alias" %8, %struct.ark_re_instance_constants.116 addrspace(2)* dereferenceable(112) "air-buffer-no-alias" %9) local_unnamed_addr #2 {
  %11 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture bitcast (i32 addrspace(2)* @_Z17timeOfDay_ternary.MTL_FC_INIT_13_i to i8 addrspace(2)*)) #3
  br i1 %11, label %12, label %21

12:                                               ; preds = %10
  %13 = load i8, i8 addrspace(2)* @_ZL31kEnableRuntimeFunctionConstants, align 1, !tbaa !44, !range !48
  %14 = icmp eq i8 %13, 0
  br i1 %14, label %19, label %15

15:                                               ; preds = %12
  %16 = getelementptr inbounds %struct.RuntimeFunctionConstants.118, %struct.RuntimeFunctionConstants.118 addrspace(2)* %6, i64 0, i32 10
  %17 = bitcast i64 addrspace(2)* %16 to i32 addrspace(2)*
  %18 = load i32, i32 addrspace(2)* %17, align 8, !tbaa !49, !alias.scope !51, !noalias !54
  br label %21

19:                                               ; preds = %12
  %20 = load i32, i32 addrspace(2)* @_ZL18ktimeOfDay_ternary, align 4, !tbaa !49
  br label %21

21:                                               ; preds = %19, %15, %10
  %22 = phi i32 [ %18, %15 ], [ %20, %19 ], [ 0, %10 ]
  %23 = icmp sgt i32 %22, -1
  br i1 %23, label %24, label %35

24:                                               ; preds = %21
  %25 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z11rainEnabled.MTL_FC_INIT_120_b) #3
  br i1 %25, label %26, label %35

26:                                               ; preds = %24
  %27 = load i8, i8 addrspace(2)* @_ZL31kEnableRuntimeFunctionConstants, align 1, !tbaa !44, !range !48
  %28 = icmp eq i8 %27, 0
  %29 = getelementptr inbounds %struct.RuntimeFunctionConstants.118, %struct.RuntimeFunctionConstants.118 addrspace(2)* %6, i64 0, i32 116
  %30 = bitcast i64 addrspace(2)* %29 to i8 addrspace(2)*
  %31 = load i8, i8 addrspace(2)* @_ZL12krainEnabled, align 1
  %32 = load i8, i8 addrspace(2)* %30, align 8
  %33 = select i1 %28, i8 %31, i8 %32
  %34 = icmp eq i8 %33, 0
  br i1 %34, label %35, label %59

35:                                               ; preds = %26, %24, %21
  br i1 %11, label %36, label %45

36:                                               ; preds = %35
  %37 = load i8, i8 addrspace(2)* @_ZL31kEnableRuntimeFunctionConstants, align 1, !tbaa !44, !range !48
  %38 = icmp eq i8 %37, 0
  br i1 %38, label %43, label %39

39:                                               ; preds = %36
  %40 = getelementptr inbounds %struct.RuntimeFunctionConstants.118, %struct.RuntimeFunctionConstants.118 addrspace(2)* %6, i64 0, i32 10
  %41 = bitcast i64 addrspace(2)* %40 to i32 addrspace(2)*
  %42 = load i32, i32 addrspace(2)* %41, align 8, !tbaa !49, !alias.scope !51, !noalias !54
  br label %45

43:                                               ; preds = %36
  %44 = load i32, i32 addrspace(2)* @_ZL18ktimeOfDay_ternary, align 4, !tbaa !49
  br label %45

45:                                               ; preds = %43, %39, %35
  %46 = phi i32 [ %42, %39 ], [ %44, %43 ], [ 0, %35 ]
  %47 = icmp slt i32 %46, 1
  br i1 %47, label %48, label %356

48:                                               ; preds = %45
  %49 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z12rain2Enabled.MTL_FC_INIT_121_b) #3
  br i1 %49, label %50, label %356

50:                                               ; preds = %48
  %51 = load i8, i8 addrspace(2)* @_ZL31kEnableRuntimeFunctionConstants, align 1, !tbaa !44, !range !48
  %52 = icmp eq i8 %51, 0
  %53 = getelementptr inbounds %struct.RuntimeFunctionConstants.118, %struct.RuntimeFunctionConstants.118 addrspace(2)* %6, i64 0, i32 117
  %54 = bitcast i64 addrspace(2)* %53 to i8 addrspace(2)*
  %55 = load i8, i8 addrspace(2)* @_ZL13krain2Enabled, align 1
  %56 = load i8, i8 addrspace(2)* %54, align 8
  %57 = select i1 %52, i8 %55, i8 %56
  %58 = icmp eq i8 %57, 0
  br i1 %58, label %356, label %59

59:                                               ; preds = %50, %26
  %60 = phi i8 [ %51, %50 ], [ %27, %26 ]
  %61 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 19
  %62 = load <2 x float>, <2 x float> addrspace(2)* %61, align 8, !tbaa !59, !alias.scope !60, !noalias !61
  %63 = extractelement <2 x float> %62, i64 0
  %64 = getelementptr inbounds %struct.ark_re_global_constants.112, %struct.ark_re_global_constants.112 addrspace(2)* %7, i64 0, i32 1
  %65 = load float, float addrspace(2)* %64, align 16, !tbaa !62, !alias.scope !65, !noalias !66
  %66 = fmul fast float %65, %63
  %67 = extractelement <2 x float> %62, i64 1
  %68 = fadd fast float %66, %67
  %69 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 12
  %70 = load <3 x float>, <3 x float> addrspace(2)* %69, align 16, !tbaa !59, !alias.scope !60, !noalias !61
  %71 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z21rainUseColorAttribute.MTL_FC_INIT_123_b) #3
  br i1 %71, label %72, label %86

72:                                               ; preds = %59
  %73 = icmp eq i8 %60, 0
  %74 = getelementptr inbounds %struct.RuntimeFunctionConstants.118, %struct.RuntimeFunctionConstants.118 addrspace(2)* %6, i64 0, i32 119
  %75 = bitcast i64 addrspace(2)* %74 to i8 addrspace(2)*
  %76 = load i8, i8 addrspace(2)* @_ZL22krainUseColorAttribute, align 1
  %77 = load i8, i8 addrspace(2)* %75, align 8
  %78 = select i1 %73, i8 %76, i8 %77
  %79 = icmp eq i8 %78, 0
  %80 = shufflevector <4 x float> %2, <4 x float> poison, <3 x i32> <i32 0, i32 1, i32 2>
  %81 = fmul fast <3 x float> %70, %80
  %82 = extractelement <4 x float> %2, i64 3
  %83 = fptrunc float %82 to half
  %84 = select i1 %79, <3 x float> %70, <3 x float> %81
  %85 = select i1 %79, half 0xH3C00, half %83
  br label %86

86:                                               ; preds = %72, %59
  %87 = phi <3 x float> [ %70, %59 ], [ %84, %72 ]
  %88 = phi half [ 0xH3C00, %59 ], [ %85, %72 ]
  %89 = extractelement <3 x float> %1, i64 0
  %90 = fptrunc float %89 to half
  %91 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 13
  %92 = load float, float addrspace(2)* %91, align 16, !tbaa !67, !alias.scope !60, !noalias !61
  %93 = extractelement <3 x float> %87, i64 1
  %94 = fdiv fast float %92, %93
  %95 = fpext half %90 to float
  %96 = fmul fast float %94, %95
  %97 = fadd fast float %68, %96
  %98 = fdiv fast float %97, %94
  %99 = tail call fast float @air.fast_trunc.f32(float %98) #3
  %100 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 14
  %101 = load float, float addrspace(2)* %100, align 4, !tbaa !70, !alias.scope !60, !noalias !61
  %102 = tail call fast float @air.fast_fmod.f32(float %99, float %101) #3
  %103 = fptrunc float %102 to half
  %104 = insertelement <2 x half> poison, half %103, i64 0
  %105 = shufflevector <2 x half> %104, <2 x half> poison, <2 x i32> zeroinitializer
  %106 = shufflevector <3 x float> %1, <3 x float> poison, <2 x i32> <i32 1, i32 2>
  %107 = tail call fast <2 x half> @air.convert.f.v2f16.f.v2f32(<2 x float> %106) #3
  %108 = fadd fast <2 x half> %107, <half 0xH3C00, half 0xH3C00>
  %109 = fmul fast <2 x half> %105, <half 0xH3CEC, half 0xH387B>
  %110 = fadd fast <2 x half> %108, %109
  %111 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 15
  %112 = load float, float addrspace(2)* %111, align 8, !tbaa !71, !alias.scope !60, !noalias !61
  %113 = extractelement <2 x half> %110, i64 0
  %114 = extractelement <2 x half> %110, i64 1
  %115 = fadd fast half %113, %114
  %116 = tail call fast half @air.fmod.f16(half %115, half 0xH4000) #3
  %117 = fadd fast half %116, 0xHBC00
  %118 = fpext half %117 to float
  %119 = fmul fast float %112, %118
  %120 = fptrunc float %119 to half
  %121 = fmul fast half %120, %120
  %122 = fmul fast half %121, 0xH3800
  %123 = fsub fast half 0xH3C00, %122
  %124 = fmul fast half %120, 0xH3155
  %125 = fmul fast half %124, %121
  %126 = fsub fast half %120, %125
  %127 = tail call fast float @air.fast_fmod.f32(float %97, float %94) #3
  %128 = fsub fast float %94, %127
  %129 = fmul fast float %128, %93
  %130 = extractelement <3 x float> %0, i64 1
  %131 = extractelement <3 x float> %87, i64 0
  %132 = fptrunc float %131 to half
  %133 = extractelement <3 x float> %87, i64 2
  %134 = fptrunc float %133 to half
  %135 = insertelement <4 x half> poison, half %132, i64 0
  %136 = insertelement <4 x half> %135, half %134, i64 2
  %137 = fadd fast float %130, %129
  %138 = fsub fast float %92, %137
  %139 = fptrunc float %138 to half
  %140 = insertelement <4 x half> poison, half %139, i64 0
  %141 = shufflevector <4 x half> %140, <4 x half> poison, <4 x i32> <i32 0, i32 undef, i32 0, i32 undef>
  %142 = fmul fast <4 x half> %141, %136
  %143 = fneg fast half %126
  %144 = extractelement <4 x half> %142, i64 0
  %145 = extractelement <4 x half> %142, i64 2
  %146 = fpext half %123 to float
  %147 = fpext half %126 to float
  %148 = fpext half %143 to float
  %149 = fpext half %144 to float
  %150 = fpext half %145 to float
  %151 = insertelement <4 x float> <float poison, float 0.000000e+00, float poison, float 0.000000e+00>, float %146, i64 0
  %152 = insertelement <4 x float> %151, float %147, i64 2
  %153 = insertelement <4 x float> <float poison, float 0.000000e+00, float poison, float 0.000000e+00>, float %148, i64 0
  %154 = insertelement <4 x float> %153, float %146, i64 2
  %155 = insertelement <4 x float> <float poison, float poison, float poison, float 1.000000e+00>, float %149, i64 0
  %156 = insertelement <4 x float> %155, float %129, i64 1
  %157 = insertelement <4 x float> %156, float %150, i64 2
  %158 = shufflevector <3 x float> %0, <3 x float> undef, <4 x i32> zeroinitializer
  %159 = fmul fast <4 x float> %152, %158
  %160 = shufflevector <3 x float> %0, <3 x float> undef, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %161 = fmul fast <4 x float> %160, <float 0.000000e+00, float 1.000000e+00, float 0.000000e+00, float 0.000000e+00>
  %162 = fadd fast <4 x float> %159, %161
  %163 = shufflevector <3 x float> %0, <3 x float> undef, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %164 = fmul fast <4 x float> %154, %163
  %165 = fadd fast <4 x float> %162, %164
  %166 = fadd fast <4 x float> %165, %157
  %167 = getelementptr inbounds %struct.ark_re_instance_constants.116, %struct.ark_re_instance_constants.116 addrspace(2)* %9, i64 0, i32 0, i32 0, i64 0
  %168 = load <4 x float>, <4 x float> addrspace(2)* %167, align 16, !tbaa.struct !72, !alias.scope !73, !noalias !74
  %169 = getelementptr inbounds %struct.ark_re_instance_constants.116, %struct.ark_re_instance_constants.116 addrspace(2)* %9, i64 0, i32 0, i32 0, i64 1
  %170 = load <4 x float>, <4 x float> addrspace(2)* %169, align 16, !tbaa.struct !75, !alias.scope !73, !noalias !74
  %171 = getelementptr inbounds %struct.ark_re_instance_constants.116, %struct.ark_re_instance_constants.116 addrspace(2)* %9, i64 0, i32 0, i32 0, i64 2
  %172 = load <4 x float>, <4 x float> addrspace(2)* %171, align 16, !tbaa.struct !76, !alias.scope !73, !noalias !74
  %173 = getelementptr inbounds %struct.ark_re_instance_constants.116, %struct.ark_re_instance_constants.116 addrspace(2)* %9, i64 0, i32 0, i32 0, i64 3
  %174 = load <4 x float>, <4 x float> addrspace(2)* %173, align 16, !tbaa.struct !77, !alias.scope !73, !noalias !74
  %175 = shufflevector <4 x float> %166, <4 x float> poison, <4 x i32> zeroinitializer
  %176 = fmul fast <4 x float> %175, %168
  %177 = shufflevector <4 x float> %166, <4 x float> undef, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %178 = fmul fast <4 x float> %177, %170
  %179 = fadd fast <4 x float> %176, %178
  %180 = shufflevector <4 x float> %166, <4 x float> undef, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %181 = fmul fast <4 x float> %180, %172
  %182 = fadd fast <4 x float> %179, %181
  %183 = shufflevector <4 x float> %166, <4 x float> undef, <4 x i32> <i32 3, i32 3, i32 3, i32 3>
  %184 = fmul fast <4 x float> %183, %174
  %185 = fadd fast <4 x float> %182, %184
  %186 = getelementptr inbounds %struct.ark_re_global_constants.112, %struct.ark_re_global_constants.112 addrspace(2)* %7, i64 0, i32 0
  %187 = load <3 x float>, <3 x float> addrspace(2)* %186, align 16, !tbaa !59, !alias.scope !65, !noalias !66
  %188 = tail call fast <3 x half> @air.convert.f.v3f16.f.v3f32(<3 x float> %187) #3
  %189 = shufflevector <4 x float> %185, <4 x float> poison, <3 x i32> <i32 0, i32 1, i32 2>
  %190 = tail call fast <3 x half> @air.convert.f.v3f16.f.v3f32(<3 x float> %189) #3
  %191 = fadd fast <3 x half> %190, %188
  %192 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 2, i32 0, i64 0
  %193 = load <4 x float>, <4 x float> addrspace(2)* %192, align 16, !tbaa.struct !72, !alias.scope !60, !noalias !61
  %194 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 2, i32 0, i64 1
  %195 = load <4 x float>, <4 x float> addrspace(2)* %194, align 16, !tbaa.struct !75, !alias.scope !60, !noalias !61
  %196 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 2, i32 0, i64 2
  %197 = load <4 x float>, <4 x float> addrspace(2)* %196, align 16, !tbaa.struct !76, !alias.scope !60, !noalias !61
  %198 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 2, i32 0, i64 3
  %199 = load <4 x float>, <4 x float> addrspace(2)* %198, align 16, !tbaa.struct !77, !alias.scope !60, !noalias !61
  %200 = getelementptr inbounds %struct.ark_re_instance_constants.116, %struct.ark_re_instance_constants.116 addrspace(2)* %9, i64 0, i32 1, i32 0, i64 0
  %201 = load <3 x float>, <3 x float> addrspace(2)* %200, align 16, !tbaa.struct !75, !alias.scope !73, !noalias !74
  %202 = getelementptr inbounds %struct.ark_re_instance_constants.116, %struct.ark_re_instance_constants.116 addrspace(2)* %9, i64 0, i32 1, i32 0, i64 1
  %203 = load <3 x float>, <3 x float> addrspace(2)* %202, align 16, !tbaa.struct !76, !alias.scope !73, !noalias !74
  %204 = getelementptr inbounds %struct.ark_re_instance_constants.116, %struct.ark_re_instance_constants.116 addrspace(2)* %9, i64 0, i32 1, i32 0, i64 2
  %205 = load <3 x float>, <3 x float> addrspace(2)* %204, align 16, !tbaa.struct !77, !alias.scope !73, !noalias !74
  %206 = shufflevector <3 x float> %201, <3 x float> %203, <3 x i32> <i32 0, i32 3, i32 undef>
  %207 = shufflevector <3 x float> %206, <3 x float> %205, <3 x i32> <i32 0, i32 1, i32 3>
  %208 = shufflevector <3 x float> %201, <3 x float> %203, <3 x i32> <i32 1, i32 4, i32 undef>
  %209 = shufflevector <3 x float> %208, <3 x float> %205, <3 x i32> <i32 0, i32 1, i32 4>
  %210 = shufflevector <3 x float> %201, <3 x float> %203, <3 x i32> <i32 2, i32 5, i32 undef>
  %211 = shufflevector <3 x float> %210, <3 x float> %205, <3 x i32> <i32 0, i32 1, i32 5>
  %212 = shufflevector <4 x float> %174, <4 x float> poison, <3 x i32> <i32 0, i32 1, i32 2>
  %213 = fneg fast <3 x float> %212
  %214 = shufflevector <3 x float> %213, <3 x float> poison, <3 x i32> zeroinitializer
  %215 = fmul fast <3 x float> %207, %214
  %216 = shufflevector <3 x float> %213, <3 x float> undef, <3 x i32> <i32 1, i32 1, i32 1>
  %217 = fmul fast <3 x float> %209, %216
  %218 = fadd fast <3 x float> %215, %217
  %219 = shufflevector <3 x float> %213, <3 x float> undef, <3 x i32> <i32 2, i32 2, i32 2>
  %220 = fmul fast <3 x float> %211, %219
  %221 = fadd fast <3 x float> %218, %220
  %222 = shufflevector <3 x float> %207, <3 x float> poison, <4 x i32> <i32 0, i32 1, i32 2, i32 undef>
  %223 = insertelement <4 x float> %222, float 0.000000e+00, i64 3
  %224 = shufflevector <3 x float> %209, <3 x float> poison, <4 x i32> <i32 0, i32 1, i32 2, i32 undef>
  %225 = insertelement <4 x float> %224, float 0.000000e+00, i64 3
  %226 = shufflevector <3 x float> %211, <3 x float> poison, <4 x i32> <i32 0, i32 1, i32 2, i32 undef>
  %227 = insertelement <4 x float> %226, float 0.000000e+00, i64 3
  %228 = shufflevector <3 x float> %221, <3 x float> poison, <4 x i32> <i32 0, i32 1, i32 2, i32 undef>
  %229 = insertelement <4 x float> %228, float 1.000000e+00, i64 3
  %230 = fneg fast <3 x float> %187
  %231 = shufflevector <3 x float> %230, <3 x float> undef, <4 x i32> zeroinitializer
  %232 = fmul fast <4 x float> %223, %231
  %233 = shufflevector <3 x float> %230, <3 x float> undef, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %234 = fmul fast <4 x float> %225, %233
  %235 = fadd fast <4 x float> %232, %234
  %236 = shufflevector <3 x float> %230, <3 x float> undef, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %237 = fmul fast <4 x float> %227, %236
  %238 = fadd fast <4 x float> %235, %237
  %239 = fadd fast <4 x float> %238, %229
  %240 = shufflevector <3 x float> %201, <3 x float> poison, <4 x i32> zeroinitializer
  %241 = fmul fast <4 x float> %240, %193
  %242 = shufflevector <3 x float> %203, <3 x float> poison, <4 x i32> zeroinitializer
  %243 = fmul fast <4 x float> %242, %195
  %244 = fadd fast <4 x float> %243, %241
  %245 = shufflevector <3 x float> %205, <3 x float> poison, <4 x i32> zeroinitializer
  %246 = fmul fast <4 x float> %245, %197
  %247 = fadd fast <4 x float> %244, %246
  %248 = shufflevector <3 x float> %201, <3 x float> poison, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %249 = fmul fast <4 x float> %248, %193
  %250 = shufflevector <3 x float> %203, <3 x float> poison, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %251 = fmul fast <4 x float> %250, %195
  %252 = fadd fast <4 x float> %251, %249
  %253 = shufflevector <3 x float> %205, <3 x float> poison, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %254 = fmul fast <4 x float> %253, %197
  %255 = fadd fast <4 x float> %252, %254
  %256 = shufflevector <3 x float> %201, <3 x float> poison, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %257 = fmul fast <4 x float> %256, %193
  %258 = shufflevector <3 x float> %203, <3 x float> poison, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %259 = fmul fast <4 x float> %258, %195
  %260 = fadd fast <4 x float> %259, %257
  %261 = shufflevector <3 x float> %205, <3 x float> poison, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %262 = fmul fast <4 x float> %261, %197
  %263 = fadd fast <4 x float> %260, %262
  %264 = shufflevector <4 x float> %239, <4 x float> poison, <4 x i32> zeroinitializer
  %265 = fmul fast <4 x float> %264, %193
  %266 = shufflevector <4 x float> %239, <4 x float> undef, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %267 = fmul fast <4 x float> %266, %195
  %268 = fadd fast <4 x float> %265, %267
  %269 = shufflevector <4 x float> %239, <4 x float> undef, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %270 = fmul fast <4 x float> %269, %197
  %271 = fadd fast <4 x float> %268, %270
  %272 = shufflevector <4 x float> %239, <4 x float> undef, <4 x i32> <i32 3, i32 3, i32 3, i32 3>
  %273 = fmul fast <4 x float> %272, %199
  %274 = fadd fast <4 x float> %271, %273
  %275 = tail call fast <4 x half> @air.convert.f.v4f16.f.v4f32(<4 x float> %247) #3
  %276 = tail call fast <4 x half> @air.convert.f.v4f16.f.v4f32(<4 x float> %255) #3
  %277 = tail call fast <4 x half> @air.convert.f.v4f16.f.v4f32(<4 x float> %263) #3
  %278 = tail call fast <4 x half> @air.convert.f.v4f16.f.v4f32(<4 x float> %274) #3
  %279 = shufflevector <3 x half> %191, <3 x half> undef, <4 x i32> <i32 0, i32 0, i32 0, i32 undef>
  %280 = fmul fast <4 x half> %275, %279
  %281 = shufflevector <3 x half> %191, <3 x half> undef, <4 x i32> <i32 1, i32 1, i32 1, i32 undef>
  %282 = fmul fast <4 x half> %276, %281
  %283 = shufflevector <3 x half> %191, <3 x half> undef, <4 x i32> <i32 2, i32 2, i32 2, i32 undef>
  %284 = fmul fast <4 x half> %277, %283
  %285 = fadd fast <4 x half> %282, %280
  %286 = fadd fast <4 x half> %285, %278
  %287 = fadd fast <4 x half> %286, %284
  %288 = shufflevector <4 x half> %287, <4 x half> poison, <3 x i32> <i32 0, i32 1, i32 2>
  %289 = tail call i1 @air.is_function_constant_defined(i8 addrspace(2)* nocapture @_Z23rainDirectionedLighting.MTL_FC_INIT_122_b) #3
  br i1 %289, label %290, label %310

290:                                              ; preds = %86
  %291 = load i8, i8 addrspace(2)* @_ZL31kEnableRuntimeFunctionConstants, align 1, !tbaa !44, !range !48
  %292 = icmp eq i8 %291, 0
  %293 = getelementptr inbounds %struct.RuntimeFunctionConstants.118, %struct.RuntimeFunctionConstants.118 addrspace(2)* %6, i64 0, i32 118
  %294 = bitcast i64 addrspace(2)* %293 to i8 addrspace(2)*
  %295 = load i8, i8 addrspace(2)* @_ZL24krainDirectionedLighting, align 1
  %296 = load i8, i8 addrspace(2)* %294, align 8
  %297 = select i1 %292, i8 %295, i8 %296
  %298 = icmp eq i8 %297, 0
  br i1 %298, label %310, label %299

299:                                              ; preds = %290
  %300 = tail call fast half @air.dot.v3f16(<3 x half> %288, <3 x half> %288) #3
  %301 = tail call fast half @air.rsqrt.f16(half %300) #3
  %302 = insertelement <3 x half> poison, half %301, i64 0
  %303 = shufflevector <3 x half> %302, <3 x half> poison, <3 x i32> zeroinitializer
  %304 = fmul fast <3 x half> %303, %288
  %305 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 11
  %306 = load <3 x float>, <3 x float> addrspace(2)* %305, align 16, !tbaa !59, !alias.scope !60, !noalias !61
  %307 = tail call fast <3 x half> @air.convert.f.v3f16.f.v3f32(<3 x float> %306) #3
  %308 = tail call fast half @air.dot.v3f16(<3 x half> %304, <3 x half> %307) #3
  %309 = tail call fast half @air.saturate.f16(half %308) #3
  br label %310

310:                                              ; preds = %299, %290, %86
  %311 = phi half [ %309, %299 ], [ undef, %290 ], [ undef, %86 ]
  %312 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 16
  %313 = load float, float addrspace(2)* %312, align 4, !tbaa !78, !alias.scope !60, !noalias !61
  %314 = getelementptr inbounds %struct.ark_rain_Uniforms, %struct.ark_rain_Uniforms addrspace(2)* %3, i64 0, i32 17
  %315 = load float, float addrspace(2)* %314, align 16, !tbaa !79, !alias.scope !60, !noalias !61
  %316 = fsub fast float %313, %315
  %317 = tail call fast float @air.fast_fmax.f32(float 0x3810000000000000, float %316) #3
  %318 = fdiv fast float 1.000000e+00, %317
  %319 = fptrunc float %318 to half
  %320 = extractelement <4 x half> %287, i64 1
  %321 = fpext half %320 to float
  %322 = fsub fast float %321, %315
  %323 = fpext half %319 to float
  %324 = fmul fast float %322, %323
  %325 = tail call fast float @air.fast_saturate.f32(float %324) #3
  %326 = fptrunc float %325 to half
  %327 = getelementptr inbounds %struct.ark_re_view_constants.114, %struct.ark_re_view_constants.114 addrspace(2)* %8, i64 0, i32 3
  %328 = load i32, i32 addrspace(2)* %327, align 4, !tbaa !80, !alias.scope !82, !noalias !83
  %329 = icmp eq i32 %328, 0
  %330 = getelementptr inbounds %struct.ark_re_view_constants.114, %struct.ark_re_view_constants.114 addrspace(2)* %8, i64 0, i32 2
  %331 = load i32, i32 addrspace(2)* %330, align 16, !tbaa !84, !alias.scope !82, !noalias !83
  %332 = add i32 %331, 65535
  %333 = and i32 %332, %4
  %334 = trunc i32 %333 to i16
  %335 = select i1 %329, i16 %334, i16 %5
  %336 = zext i16 %335 to i64
  %337 = getelementptr inbounds %struct.ark_re_view_constants.114, %struct.ark_re_view_constants.114 addrspace(2)* %8, i64 0, i32 0, i64 %336, i32 0, i64 0
  %338 = load <4 x float>, <4 x float> addrspace(2)* %337, align 16, !tbaa !59, !alias.scope !82, !noalias !83
  %339 = shufflevector <4 x float> %185, <4 x float> poison, <4 x i32> zeroinitializer
  %340 = fmul fast <4 x float> %338, %339
  %341 = getelementptr inbounds %struct.ark_re_view_constants.114, %struct.ark_re_view_constants.114 addrspace(2)* %8, i64 0, i32 0, i64 %336, i32 0, i64 1
  %342 = load <4 x float>, <4 x float> addrspace(2)* %341, align 16, !tbaa !59, !alias.scope !82, !noalias !83
  %343 = shufflevector <4 x float> %185, <4 x float> undef, <4 x i32> <i32 1, i32 1, i32 1, i32 1>
  %344 = fmul fast <4 x float> %342, %343
  %345 = fadd fast <4 x float> %344, %340
  %346 = getelementptr inbounds %struct.ark_re_view_constants.114, %struct.ark_re_view_constants.114 addrspace(2)* %8, i64 0, i32 0, i64 %336, i32 0, i64 2
  %347 = load <4 x float>, <4 x float> addrspace(2)* %346, align 16, !tbaa !59, !alias.scope !82, !noalias !83
  %348 = shufflevector <4 x float> %185, <4 x float> undef, <4 x i32> <i32 2, i32 2, i32 2, i32 2>
  %349 = fmul fast <4 x float> %347, %348
  %350 = fadd fast <4 x float> %345, %349
  %351 = getelementptr inbounds %struct.ark_re_view_constants.114, %struct.ark_re_view_constants.114 addrspace(2)* %8, i64 0, i32 0, i64 %336, i32 0, i64 3
  %352 = load <4 x float>, <4 x float> addrspace(2)* %351, align 16, !tbaa !59, !alias.scope !82, !noalias !83
  %353 = shufflevector <4 x float> %185, <4 x float> undef, <4 x i32> <i32 3, i32 3, i32 3, i32 3>
  %354 = fmul fast <4 x float> %352, %353
  %355 = fadd fast <4 x float> %350, %354
  br label %356

356:                                              ; preds = %310, %50, %48, %45
  %357 = phi <4 x float> [ %355, %310 ], [ <float -1.000000e+00, float -1.000000e+00, float -1.000000e+00, float 1.000000e+00>, %48 ], [ <float -1.000000e+00, float -1.000000e+00, float -1.000000e+00, float 1.000000e+00>, %50 ], [ <float -1.000000e+00, float -1.000000e+00, float -1.000000e+00, float 1.000000e+00>, %45 ]
  %358 = phi half [ %326, %310 ], [ undef, %48 ], [ undef, %50 ], [ undef, %45 ]
  %359 = phi half [ %88, %310 ], [ undef, %48 ], [ undef, %50 ], [ undef, %45 ]
  %360 = phi half [ %311, %310 ], [ undef, %48 ], [ undef, %50 ], [ undef, %45 ]
  %361 = insertvalue <{ <4 x float>, half, half, half }> undef, <4 x float> %357, 0
  %362 = insertvalue <{ <4 x float>, half, half, half }> %361, half %358, 1
  %363 = insertvalue <{ <4 x float>, half, half, half }> %362, half %359, 2
  %364 = insertvalue <{ <4 x float>, half, half, half }> %363, half %360, 3
  ret <{ <4 x float>, half, half, half }> %364
}

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare float @air.fast_saturate.f32(float) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare float @air.fast_fmax.f32(float, float) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare half @air.saturate.f16(half) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare half @air.dot.v3f16(<3 x half>, <3 x half>) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare <3 x half> @air.convert.f.v3f16.f.v3f32(<3 x float>) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare half @air.rsqrt.f16(half) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare <4 x half> @air.convert.f.v4f16.f.v4f32(<4 x float>) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare float @air.fast_fmod.f32(float, float) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare half @air.fmod.f16(half, half) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare <2 x half> @air.convert.f.v2f16.f.v2f32(<2 x float>) local_unnamed_addr #1

; Function Attrs: mustprogress nofree nosync nounwind readnone willreturn
declare float @air.fast_trunc.f32(float) local_unnamed_addr #1

attributes #0 = { mustprogress nofree nosync nounwind willreturn "approx-func-fp-math"="true" "frame-pointer"="all" "min-legal-vector-width"="0" "no-builtins" "no-infs-fp-math"="true" "no-nans-fp-math"="true" "no-signed-zeros-fp-math"="true" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "unsafe-fp-math"="true" }
attributes #1 = { mustprogress nofree nosync nounwind readnone willreturn }
attributes #2 = { mustprogress nofree nosync nounwind readonly willreturn "approx-func-fp-math"="true" "frame-pointer"="all" "min-legal-vector-width"="128" "no-builtins" "no-infs-fp-math"="true" "no-nans-fp-math"="true" "no-signed-zeros-fp-math"="true" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "unsafe-fp-math"="true" }
attributes #3 = { nounwind readnone willreturn }

!llvm.module.flags = !{!0, !1, !2, !3, !4, !5, !6, !7, !8}
!llvm.ident = !{!9}
!air.version = !{!10}
!air.language_version = !{!11}
!air.compile_options = !{!12, !13, !14}
!air.vertex = !{!15}
!air.function_constants = !{!38, !39, !40, !41, !42, !43}

!0 = !{i32 2, !"SDK Version", [2 x i32] [i32 2, i32 1]}
!1 = !{i32 1, !"wchar_size", i32 4}
!2 = !{i32 7, !"frame-pointer", i32 2}
!3 = !{i32 7, !"air.max_device_buffers", i32 31}
!4 = !{i32 7, !"air.max_constant_buffers", i32 31}
!5 = !{i32 7, !"air.max_threadgroup_buffers", i32 31}
!6 = !{i32 7, !"air.max_textures", i32 128}
!7 = !{i32 7, !"air.max_read_write_textures", i32 8}
!8 = !{i32 7, !"air.max_samplers", i32 16}
!9 = !{!"Apple metal version 32023.368 (metalfe-32023.368)"}
!10 = !{i32 2, i32 7, i32 0}
!11 = !{!"Metal", i32 3, i32 2, i32 0}
!12 = !{!"air.compile.denorms_disable"}
!13 = !{!"air.compile.fast_math_enable"}
!14 = !{!"air.compile.framebuffer_fetch_enable"}
!15 = !{<{ <4 x float>, half, half, half }> (<3 x float>, <3 x float>, <4 x float>, %struct.ark_rain_Uniforms addrspace(2)*, i32, i16, %struct.RuntimeFunctionConstants.118 addrspace(2)*, %struct.ark_re_global_constants.112 addrspace(2)*, %struct.ark_re_view_constants.114 addrspace(2)*, %struct.ark_re_instance_constants.116 addrspace(2)*)* @ark_rain_Vertex, !16, !21}
!16 = !{!17, !18, !19, !20}
!17 = !{!"air.position", !"air.invariant", !"air.arg_type_name", !"float4", !"air.arg_name", !"screenPosition"}
!18 = !{!"air.vertex_output", !"generated(9colorLerpDh)", !"air.shared", !"air.arg_type_name", !"half", !"air.arg_name", !"colorLerp"}
!19 = !{!"air.vertex_output", !"generated(9alphaMaskDh)", !"air.shared", !"air.arg_type_name", !"half", !"air.arg_name", !"alphaMask"}
!20 = !{!"air.vertex_output", !"generated(30dotDirectionalLightingPositionDh)", !"air.shared", !"air.arg_type_name", !"half", !"air.arg_name", !"dotDirectionalLightingPosition"}
!21 = !{!22, !23, !24, !25, !27, !28, !29, !32, !34, !36}
!22 = !{i32 0, !"air.vertex_input", !"air.location_index", i32 0, i32 1, !"air.arg_type_name", !"float3", !"air.arg_name", !"position"}
!23 = !{i32 1, !"air.vertex_input", !"air.location_index", i32 1, i32 1, !"air.arg_type_name", !"float3", !"air.arg_name", !"particleID"}
!24 = !{i32 2, !"air.vertex_input", !"air.location_index", i32 2, i32 1, !"air.arg_type_name", !"float4", !"air.arg_name", !"color"}
!25 = !{i32 3, !"air.buffer", !"air.buffer_size", i32 256, !"air.location_index", i32 0, i32 1, !"air.read", !"air.address_space", i32 2, !"air.struct_type_info", !26, !"air.arg_type_size", i32 256, !"air.arg_type_align_size", i32 16, !"air.arg_type_name", !"ark_rain_Uniforms", !"air.arg_name", !"uniforms"}
!26 = !{i32 0, i32 4, i32 0, !"float", !"timeOfDay", i32 16, i32 64, i32 0, !"float4x4", !"objectToRoot", i32 80, i32 16, i32 0, !"float4", !"emissive_colorLayer1_top", i32 96, i32 16, i32 0, !"float4", !"emissive_colorLayer1_bottom", i32 112, i32 16, i32 0, !"float4", !"emissive_colorLayer2_top", i32 128, i32 16, i32 0, !"float4", !"emissive_colorLayer2_bottom", i32 144, i32 4, i32 0, !"float", !"ditherOpacity", i32 148, i32 4, i32 0, !"float", !"fadeDirection", i32 160, i32 16, i32 0, !"float4", !"rain_directionalLightingColor", i32 176, i32 16, i32 0, !"float3", !"rain_directionalLightingDirection", i32 192, i32 16, i32 0, !"float3", !"rain_dropSpeed", i32 208, i32 4, i32 0, !"float", !"rain_dropHeight", i32 212, i32 4, i32 0, !"float", !"rain_repeatCycleDropCount", i32 216, i32 4, i32 0, !"float", !"rain_maxRadianOffset", i32 220, i32 4, i32 0, !"float", !"rain_colorLerpCeiling", i32 224, i32 4, i32 0, !"float", !"rain_colorLerpFloor", i32 232, i32 8, i32 0, !"float2", !"timeScale_transform", i32 240, i32 4, i32 0, !"float", !"shaderGamma", i32 244, i32 4, i32 0, !"float", !"invShaderGamma", i32 248, i32 4, i32 0, !"uint", !"debugMipMode"}
!27 = !{i32 4, !"air.instance_id", !"air.arg_type_name", !"uint", !"air.arg_name", !"instanceID"}
!28 = !{i32 5, !"air.amplification_id", !"air.arg_type_name", !"ushort", !"air.arg_name", !"amplificationID"}
!29 = !{i32 6, !"air.function_constant", !30, !"air.buffer", !"air.buffer_size", i32 1224, !"air.location_index", i32 1, i32 1, !"air.read", !"air.address_space", i32 2, !"air.struct_type_info", !31, !"air.arg_type_size", i32 1224, !"air.arg_type_align_size", i32 8, !"air.arg_type_name", !"RuntimeFunctionConstants", !"air.arg_name", !"runtimeFunctionConstants"}
!30 = !{i8 addrspace(2)* @__metal_implicit_fc_pred_0, !"bool", !"EnableRuntimeFunctionConstants"}
!31 = !{i32 0, i32 8, i32 0, !"ulong", !"EnableDitherFade", i32 8, i32 8, i32 0, !"ulong", !"EnableADRSupport", i32 16, i32 8, i32 0, !"ulong", !"EnableShaderGamma", i32 24, i32 8, i32 0, !"ulong", !"EnableTrilinearFiltering", i32 32, i32 8, i32 0, !"ulong", !"EnableAnisotropicFiltering", i32 40, i32 8, i32 0, !"ulong", !"uvTransformationIsEnabled", i32 48, i32 8, i32 0, !"ulong", !"Cutout", i32 56, i32 8, i32 0, !"ulong", !"sharpenedAlphaToCoverage", i32 64, i32 8, i32 0, !"ulong", !"forceAlphaToOne", i32 72, i32 8, i32 0, !"ulong", !"runtimeEnabled_reduceMotionMode", i32 80, i32 8, i32 0, !"ulong", !"timeOfDay_ternary", i32 88, i32 8, i32 0, !"ulong", !"EnableTimeOfDayBlending", i32 96, i32 8, i32 0, !"ulong", !"isEnabled_sv", i32 104, i32 8, i32 0, !"ulong", !"runtimeEnabled_sv", i32 112, i32 8, i32 0, !"ulong", !"surfaceUseTrilinear_sv", i32 120, i32 8, i32 0, !"ulong", !"surfaceUseAnisotropic_sv", i32 128, i32 8, i32 0, !"ulong", !"emissive_layer1IsEnabled", i32 136, i32 8, i32 0, !"ulong", !"emissive_layer2IsEnabled", i32 144, i32 8, i32 0, !"ulong", !"emissive_layer1_textureRepeat", i32 152, i32 8, i32 0, !"ulong", !"emissive_layer2_textureRepeat", i32 160, i32 8, i32 0, !"ulong", !"uvFlipbookIsEnabled", i32 168, i32 8, i32 0, !"ulong", !"uvFlipbookAnimationIsEnabled", i32 176, i32 8, i32 0, !"ulong", !"uvFlipbookAnimation2IsEnabled", i32 184, i32 8, i32 0, !"ulong", !"uvFlipbookAnimation_lerpEnabled", i32 192, i32 8, i32 0, !"ulong", !"uvFlipbookAnimation_isSingleChannel", i32 200, i32 8, i32 0, !"ulong", !"skydome_layer1CloudsAreEnabled", i32 208, i32 8, i32 0, !"ulong", !"skydome_layer2CloudsAreEnabled", i32 216, i32 8, i32 0, !"ulong", !"skydome_layer1Static_enabled", i32 224, i32 8, i32 0, !"ulong", !"skydome_layer2Static_enabled", i32 232, i32 8, i32 0, !"ulong", !"skydome_layer1IsAnimated", i32 240, i32 8, i32 0, !"ulong", !"skydome_layer2IsAnimated", i32 248, i32 8, i32 0, !"ulong", !"skydome_layer1Clouds_animated", i32 256, i32 8, i32 0, !"ulong", !"skydome_layer2Clouds_animated", i32 264, i32 8, i32 0, !"ulong", !"skydome_layer1Base_useFlowmap", i32 272, i32 8, i32 0, !"ulong", !"skydome_layer2Base_useFlowmap", i32 280, i32 8, i32 0, !"ulong", !"skydome_layer1Clouds_useFlowmap", i32 288, i32 8, i32 0, !"ulong", !"skydome_layer2Clouds_useFlowmap", i32 296, i32 8, i32 0, !"ulong", !"skydome_layer1StarsAreEnabled", i32 304, i32 8, i32 0, !"ulong", !"skydome_layer2StarsAreEnabled", i32 312, i32 8, i32 0, !"ulong", !"skydome_flipCubemapUp", i32 320, i32 8, i32 0, !"ulong", !"skydome_starsAreCubemap", i32 328, i32 8, i32 0, !"ulong", !"skydome_staticIsCubemap", i32 336, i32 8, i32 0, !"ulong", !"skydome_usePaddedCubemap", i32 344, i32 8, i32 0, !"ulong", !"skydome_readStarLuminanceFromBaseMap", i32 352, i32 8, i32 0, !"ulong", !"skydome_invertStarTwinkleRange", i32 360, i32 8, i32 0, !"ulong", !"skydome_distantProjection", i32 368, i32 8, i32 0, !"ulong", !"inlineCloud_isEnabled", i32 376, i32 8, i32 0, !"ulong", !"inlineCloud_flowEnabled", i32 384, i32 8, i32 0, !"ulong", !"inlineCloud_flowMapEnabled", i32 392, i32 8, i32 0, !"ulong", !"inlineCloud_receives_sv", i32 400, i32 8, i32 0, !"ulong", !"inlineCloud_shadowColorEnabled", i32 408, i32 8, i32 0, !"ulong", !"cloudFlowLayer_isEnabled", i32 416, i32 8, i32 0, !"ulong", !"cloudFlowLayer_receives_sv", i32 424, i32 8, i32 0, !"ulong", !"cloudFlowLayer_shadowColorEnabled", i32 432, i32 8, i32 0, !"ulong", !"cloudFlowLayer_flowMapEnabled", i32 440, i32 8, i32 0, !"ulong", !"cloudShadows_areEnabled", i32 448, i32 8, i32 0, !"ulong", !"cloudShadows_layer2Enabled", i32 456, i32 8, i32 0, !"ulong", !"cloudShadows_useAmbient", i32 464, i32 8, i32 0, !"ulong", !"cloudShadows_useColorTint", i32 472, i32 8, i32 0, !"ulong", !"cloudShadows_usePerPixel", i32 480, i32 8, i32 0, !"ulong", !"cloudShadows_saturationEffectEnabled", i32 488, i32 8, i32 0, !"ulong", !"inlineFlipbook_layer1IsEnabled", i32 496, i32 8, i32 0, !"ulong", !"inlineFlipbook_layer2IsEnabled", i32 504, i32 8, i32 0, !"ulong", !"inlineFlipbook_isShadow", i32 512, i32 8, i32 0, !"ulong", !"inlineFlipbook_isSingleChannel", i32 520, i32 8, i32 0, !"ulong", !"inlineFlipbookAndCloudShadow_compositeMode", i32 528, i32 8, i32 0, !"ulong", !"inlineFlipbookAndCloudShadow_limitMinimumMipLevel", i32 536, i32 8, i32 0, !"ulong", !"inlineFlipbook_enableTrilinearFiltering", i32 544, i32 8, i32 0, !"ulong", !"inlineFlipbook_enableAnisotropicFiltering", i32 552, i32 8, i32 0, !"ulong", !"specular_enabled", i32 560, i32 8, i32 0, !"ulong", !"specular2_enabled", i32 568, i32 8, i32 0, !"ulong", !"specular_normalRoughnessIsEnabled1", i32 576, i32 8, i32 0, !"ulong", !"specular_normalRoughnessIsEnabled2", i32 584, i32 8, i32 0, !"ulong", !"specular_normalMapFlipG1", i32 592, i32 8, i32 0, !"ulong", !"specular_normalMapFlipG2", i32 600, i32 8, i32 0, !"ulong", !"specular_normalRoughnessUsePointSampler1", i32 608, i32 8, i32 0, !"ulong", !"specular_normalRoughnessUsePointSampler2", i32 616, i32 8, i32 0, !"ulong", !"specular_specularComponentEnabled", i32 624, i32 8, i32 0, !"ulong", !"specular2_specularComponentEnabled", i32 632, i32 8, i32 0, !"ulong", !"specular_fresnelComponentEnabled", i32 640, i32 8, i32 0, !"ulong", !"specular2_fresnelComponentEnabled", i32 648, i32 8, i32 0, !"ulong", !"specular_normal_roughness_layer1_type", i32 656, i32 8, i32 0, !"ulong", !"specular_normal_roughness_layer2_type", i32 664, i32 8, i32 0, !"ulong", !"specular_trilinearFilteringEnabled", i32 672, i32 8, i32 0, !"ulong", !"specular_anisotropicFilteringEnabled", i32 680, i32 8, i32 0, !"ulong", !"specular_parallaxEnabled", i32 688, i32 8, i32 0, !"ulong", !"specular_normalMapUVTransformationIsEnabled", i32 696, i32 8, i32 0, !"ulong", !"specular_useGlintMap", i32 704, i32 8, i32 0, !"ulong", !"specular_clampIntensityToOne", i32 712, i32 8, i32 0, !"ulong", !"specular_scaledByCloudShadows", i32 720, i32 8, i32 0, !"ulong", !"trunkTwistEnabled", i32 728, i32 8, i32 0, !"ulong", !"treeAnimated_trunkTwist2Enabled", i32 736, i32 8, i32 0, !"ulong", !"trunkSwayEnabled", i32 744, i32 8, i32 0, !"ulong", !"treeAnimated_trunkSway2Enabled", i32 752, i32 8, i32 0, !"ulong", !"branchTwistEnabled", i32 760, i32 8, i32 0, !"ulong", !"treeAnimated_branchTwist2Enabled", i32 768, i32 8, i32 0, !"ulong", !"branchSwayEnabled", i32 776, i32 8, i32 0, !"ulong", !"treeAnimated_branchSway2Enabled", i32 784, i32 8, i32 0, !"ulong", !"leafTwistEnabled", i32 792, i32 8, i32 0, !"ulong", !"treeAnimated_leafTwist2Enabled", i32 800, i32 8, i32 0, !"ulong", !"TreeWindNoiseEnabled", i32 808, i32 8, i32 0, !"ulong", !"treeAnimated_windNoise2Enabled", i32 816, i32 8, i32 0, !"ulong", !"TreeLullEnabled", i32 824, i32 8, i32 0, !"ulong", !"treeAnimated_lull2Enabled", i32 832, i32 8, i32 0, !"ulong", !"treeAnimated_flowMapAnimEnabled", i32 840, i32 8, i32 0, !"ulong", !"treeAnimated_flowMapAnim2Enabled", i32 848, i32 8, i32 0, !"ulong", !"treeAnimated_useTextureForCurve", i32 856, i32 8, i32 0, !"ulong", !"vegetationCard_vertexSwayEnabled", i32 864, i32 8, i32 0, !"ulong", !"vegetationCard_vertexSway2Enabled", i32 872, i32 8, i32 0, !"ulong", !"vegetationCard_flowMapAnimEnabled", i32 880, i32 8, i32 0, !"ulong", !"vegetationCard_flowMapAnim2Enabled", i32 888, i32 8, i32 0, !"ulong", !"vegetationCard_vertexSwayUsesTangent", i32 896, i32 8, i32 0, !"ulong", !"vegetationAnimated_vertexAnimationIsEnabled", i32 904, i32 8, i32 0, !"ulong", !"vegetationAnimated_vertexAnimation2IsEnabled", i32 912, i32 8, i32 0, !"ulong", !"vegetationAnimated_pivotSamplingMode", i32 920, i32 8, i32 0, !"ulong", !"flowMapAnim_enableTrilinearFiltering", i32 928, i32 8, i32 0, !"ulong", !"rainEnabled", i32 936, i32 8, i32 0, !"ulong", !"rain2Enabled", i32 944, i32 8, i32 0, !"ulong", !"rainDirectionedLighting", i32 952, i32 8, i32 0, !"ulong", !"rainUseColorAttribute", i32 960, i32 8, i32 0, !"ulong", !"ibl_layer1IsEnabled", i32 968, i32 8, i32 0, !"ulong", !"ibl_layer2IsEnabled", i32 976, i32 8, i32 0, !"ulong", !"water_iblLayer1HasCombinedDayNight", i32 984, i32 8, i32 0, !"ulong", !"ibl_layer1IsPrefiltered", i32 992, i32 8, i32 0, !"ulong", !"ibl_layer2IsPrefiltered", i32 1000, i32 8, i32 0, !"ulong", !"water_retroreflectionEnabled", i32 1008, i32 8, i32 0, !"ulong", !"isEnabled_rv", i32 1016, i32 8, i32 0, !"ulong", !"runtimeEnabled_rv", i32 1024, i32 8, i32 0, !"ulong", !"water_normalDay1Enabled", i32 1032, i32 8, i32 0, !"ulong", !"water_normalDay2Enabled", i32 1040, i32 8, i32 0, !"ulong", !"water_normalNight1Enabled", i32 1048, i32 8, i32 0, !"ulong", !"water_normalNight2Enabled", i32 1056, i32 8, i32 0, !"ulong", !"water_enableNormal1_reduceMotionMode", i32 1064, i32 8, i32 0, !"ulong", !"water_enableNormal2_reduceMotionMode", i32 1072, i32 8, i32 0, !"ulong", !"water_normalMap_useTrilinearSampling", i32 1080, i32 8, i32 0, !"ulong", !"water_normalSoftenByDistanceEnable", i32 1088, i32 8, i32 0, !"ulong", !"water_normalDay1Filtering", i32 1096, i32 8, i32 0, !"ulong", !"water_normalDay2Filtering", i32 1104, i32 8, i32 0, !"ulong", !"water_normalNight1Filtering", i32 1112, i32 8, i32 0, !"ulong", !"water_normalNight2Filtering", i32 1120, i32 8, i32 0, !"ulong", !"water_flowMapEnabled", i32 1128, i32 8, i32 0, !"ulong", !"water_flowMap2Enabled", i32 1136, i32 8, i32 0, !"ulong", !"water_flowMap_useTrilinearSampling", i32 1144, i32 8, i32 0, !"ulong", !"waterBlendRippleEnabled", i32 1152, i32 8, i32 0, !"ulong", !"waterBlendRippleRadiusRandomizationEnabled", i32 1160, i32 8, i32 0, !"ulong", !"waterBlendRipple2Enabled", i32 1168, i32 8, i32 0, !"ulong", !"waterBlendRippleMultipleWavelets", i32 1176, i32 8, i32 0, !"ulong", !"water_terrainBlendingEnabled", i32 1184, i32 8, i32 0, !"ulong", !"water_terrainBlendStyle", i32 1192, i32 8, i32 0, !"ulong", !"waterBlendFresnelEffectsEnabled", i32 1200, i32 8, i32 0, !"ulong", !"waterBlendRefractionEffectsEnabled", i32 1208, i32 8, i32 0, !"ulong", !"waterBlendCubeMapParallaxEffectEnabled", i32 1216, i32 8, i32 0, !"ulong", !"water_terrainBlendingUseBaseTexture"}
!32 = !{i32 7, !"air.buffer", !"air.buffer_size", i32 32, !"air.location_index", i32 2, i32 1, !"air.read", !"air.address_space", i32 2, !"air.struct_type_info", !33, !"air.arg_type_size", i32 32, !"air.arg_type_align_size", i32 16, !"air.arg_type_name", !"ark_re_global_constants", !"air.arg_name", !"globalConstants"}
!33 = !{i32 0, i32 16, i32 0, !"float3", !"crwsReferencePosition", i32 16, i32 4, i32 0, !"float", !"time"}
!34 = !{i32 8, !"air.buffer", !"air.buffer_size", i32 176, !"air.location_index", i32 3, i32 1, !"air.read", !"air.address_space", i32 2, !"air.struct_type_info", !35, !"air.arg_type_size", i32 176, !"air.arg_type_align_size", i32 16, !"air.arg_type_name", !"ark_re_view_constants", !"air.arg_name", !"viewConstants"}
!35 = !{i32 0, i32 64, i32 2, !"float4x4", !"crWorldToProjArray", i32 128, i32 16, i32 2, !"float3", !"crwsCameraPositionArray", i32 160, i32 4, i32 0, !"uint", !"viewportCount", i32 164, i32 4, i32 0, !"uint", !"useVertexAmplification"}
!36 = !{i32 9, !"air.buffer", !"air.buffer_size", i32 112, !"air.location_index", i32 4, i32 1, !"air.read", !"air.address_space", i32 2, !"air.struct_type_info", !37, !"air.arg_type_size", i32 112, !"air.arg_type_align_size", i32 16, !"air.arg_type_name", !"ark_re_instance_constants", !"air.arg_name", !"instanceConstants"}
!37 = !{i32 0, i32 64, i32 0, !"float4x4", !"objectToCrWorld", i32 64, i32 48, i32 0, !"float3x3", !"normalToCrWorld"}
!38 = !{i8 addrspace(2)* @_Z30EnableRuntimeFunctionConstants.MTL_FC_INIT_0_b, !"bool", !"EnableRuntimeFunctionConstants", i32 0, i1 false}
!39 = !{i32 addrspace(2)* @_Z17timeOfDay_ternary.MTL_FC_INIT_13_i, !"int", !"timeOfDay_ternary", i32 13, i1 false}
!40 = !{i8 addrspace(2)* @_Z11rainEnabled.MTL_FC_INIT_120_b, !"bool", !"rainEnabled", i32 120, i1 false}
!41 = !{i8 addrspace(2)* @_Z12rain2Enabled.MTL_FC_INIT_121_b, !"bool", !"rain2Enabled", i32 121, i1 false}
!42 = !{i8 addrspace(2)* @_Z23rainDirectionedLighting.MTL_FC_INIT_122_b, !"bool", !"rainDirectionedLighting", i32 122, i1 false}
!43 = !{i8 addrspace(2)* @_Z21rainUseColorAttribute.MTL_FC_INIT_123_b, !"bool", !"rainUseColorAttribute", i32 123, i1 false}
!44 = !{!45, !45, i64 0}
!45 = !{!"bool", !46, i64 0}
!46 = !{!"omnipotent char", !47, i64 0}
!47 = !{!"Simple C++ TBAA"}
!48 = !{i8 0, i8 2}
!49 = !{!50, !50, i64 0}
!50 = !{!"int", !46, i64 0}
!51 = !{!52}
!52 = distinct !{!52, !53, !"air-alias-scope-arg(6)"}
!53 = distinct !{!53, !"air-alias-scopes(ark_rain_Vertex)"}
!54 = !{!55, !56, !57, !58}
!55 = distinct !{!55, !53, !"air-alias-scope-arg(3)"}
!56 = distinct !{!56, !53, !"air-alias-scope-arg(7)"}
!57 = distinct !{!57, !53, !"air-alias-scope-arg(8)"}
!58 = distinct !{!58, !53, !"air-alias-scope-arg(9)"}
!59 = !{!46, !46, i64 0}
!60 = !{!55}
!61 = !{!52, !56, !57, !58}
!62 = !{!63, !64, i64 16}
!63 = !{!"_ZTS23ark_re_global_constants", !46, i64 0, !64, i64 16}
!64 = !{!"float", !46, i64 0}
!65 = !{!56}
!66 = !{!55, !52, !57, !58}
!67 = !{!68, !64, i64 208}
!68 = !{!"_ZTS17ark_rain_Uniforms", !64, i64 0, !69, i64 16, !46, i64 80, !46, i64 96, !46, i64 112, !46, i64 128, !64, i64 144, !64, i64 148, !46, i64 160, !46, i64 176, !46, i64 192, !64, i64 208, !64, i64 212, !64, i64 216, !64, i64 220, !64, i64 224, !46, i64 232, !64, i64 240, !64, i64 244, !50, i64 248}
!69 = !{!"_ZTSN5metal6matrixIfLi4ELi4EvEE", !46, i64 0}
!70 = !{!68, !64, i64 212}
!71 = !{!68, !64, i64 216}
!72 = !{i64 0, i64 64, !59}
!73 = !{!58}
!74 = !{!55, !52, !56, !57}
!75 = !{i64 0, i64 48, !59}
!76 = !{i64 0, i64 32, !59}
!77 = !{i64 0, i64 16, !59}
!78 = !{!68, !64, i64 220}
!79 = !{!68, !64, i64 224}
!80 = !{!81, !50, i64 164}
!81 = !{!"_ZTS21ark_re_view_constants", !46, i64 0, !46, i64 128, !50, i64 160, !50, i64 164}
!82 = !{!57}
!83 = !{!55, !52, !56, !58}
!84 = !{!81, !50, i64 160}

0x000000000e14d0 