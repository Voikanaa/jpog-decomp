# The part of SimJP.exe's code that is portable, tested and counted as progress. Every function in it does all that
# the original does; the classes that are only in jpog.exe below still have skeletons.
set(game_sources
  AAccessor.cpp
  AAccessor.h
  AActionPoint.cpp
  AActionPoint.h
  AActionValues.cpp
  AActionValues.h
  AAdvisorSystem.cpp
  AAdvisorSystem.h
  AAnimatableObjectCreateData.cpp
  AAnimatableObjectCreateData.h
  AAnimatableObjectType.cpp
  AAnimatableObjectType.h
  AAnimationRef.cpp
  AAnimationRef.h
  AAnimationRepos.cpp
  AAnimationRepos.h
  AAnimationState.cpp
  AAnimationState.h
  AAnimationSystem.cpp
  AAnimationSystem.h
  AAnimBreakpoint.cpp
  AAnimBreakpoint.h
  AAttachedTransform.cpp
  AAttachedTransform.h
  AAttachmentObjectTypeData.h
  AAutosaveManager.cpp
  AAutosaveManager.h
  ABehavoirSimLOD.cpp
  ABehavoirSimLOD.h
  ACollider2D.cpp
  ACollider2D.h
  ACommonBuildingData.cpp
  ACommonBuildingData.h
  AConstantNames.inl
  AConstants.cpp
  AConstants.h
  ActiveUnitInfo.h
  ADebugProfile.cpp
  ADebugProfile.h
  ADialogFieldManager.cpp
  ADialogFieldManager.h
  ADinoConstants.cpp
  ADinoConstants.h
  ADinoEventTypes.cpp
  ADinoEventTypes.h
  ADirectivesList.cpp
  ADirectivesList.h
  ADrive.cpp
  ADrive.h
  ADriveGroups.cpp
  ADriveGroups.h
  ADrivesEnumeration.cpp
  ADrivesEnumeration.h
  ADriveTypes.cpp
  ADriveTypes.h
  AExperienceModifiers.cpp
  AExperienceModifiers.h
  AFadeDist.cpp
  AFadeDist.h
  AFeatureInfo.cpp
  AFeatureInfo.h
  AFossilHuntRegion.cpp
  AFossilHuntRegion.h
  AGeom.cpp
  AGeom.h
  AGeomResults.cpp
  AGeomResults.h
  AGeomTemplate.cpp
  AGeomTemplate.h
  AGeomTemplateInstance.cpp
  AGeomTemplateInstance.h
  AInteriorNetworkNames.h
  AKinematicsObstruction.cpp
  AKinematicsObstruction.h
  ALocale.cpp
  ALocale.h
  ALocator.cpp
  ALocator.h
  AModel.cpp
  AModel.h
  AModelRepos.cpp
  AModelRepos.h
  AMoveAnimationSet.cpp
  AMoveAnimationSet.h
  ANamedAnimation.cpp
  ANamedAnimation.h
  ANeuralNet.cpp
  ANeuralNet.h
  AOptions.cpp
  AOptions.h
  AParam.cpp
  AParam.h
  AParamNamedType.cpp
  AParamNamedType.h
  AParser.cpp
  AParser.h
  APathfindingNetwork.cpp
  APathfindingNetwork.h
  APerception.cpp
  APerception.h
  APhotoAnalyserComponent.cpp
  APhotoAnalyserComponent.h
  APrim.cpp
  APrim.h
  APrimIntersection.cpp
  APrimIntersectResult.h
  APrimShapes.cpp
  APrimShapes.h
  AQualities.h
  AResearchEffect.cpp
  AResearchEffect.h
  ASaveData.cpp
  ASaveData.h
  ASecurityManager.cpp
  ASecurityManager.h
  ASteer.cpp
  ASteer.h
  ASteerInteraction.cpp
  ASteerInteraction.h
  ASteerKinematics.cpp
  ASteerKinematics.h
  ASteerTraits.cpp
  ASteerTraits.h
  ATargetController.cpp
  ATargetController.h
  AToshiAnimationSystem.cpp
  AToshiAnimationSystem.h
  ATransform.h
  ATreeDistribution.cpp
  ATreeDistribution.h
  AUnitComponent.cpp
  AUnitComponent.h
  AUnitFactory.cpp
  AUnitFactory.h
  AUnitFactoryUnitType.cpp
  AUnitFactoryUnitType.h
  AUnitProxy.cpp
  AUnitProxy.h
  AUnitStaticData.cpp
  AUnitStaticData.h
  AUnitTimer.cpp
  AUnitTimer.h
  AUnitTraits.cpp
  AUnitTraits.h
  AUnitTypeList.cpp
  AUnitTypeList.h
  AVersion.cpp
  AVersion.h
  AVisData.cpp
  AVisData.h
  AVisitorAllTypes.cpp
  AVisitorAllTypes.h
  AVisitorNameInfo.h
  AVisitorTemptation.cpp
  AVisitorTemptation.h
  AVisitorTypeInfo.cpp
  AVisitorTypeInfo.h
  GameKernel.h
  ParkState.h
  PrivateProfile.cpp
  PrivateProfile.h
  UnitLink.h
)
add_library(jpog_game STATIC ${game_sources})
target_link_libraries(jpog_game PUBLIC ppropertyparser toshi_kernel toshi_render)

if(NOT JPOG_X86)
  return()
endif()

# jpog.exe: our reimplementation of SimJP.exe. For now (x86) it links against the original engine
# DLLs for every engine function we have not reimplemented yet.
add_executable(jpog WIN32
  ${game_sources}
  AApplication.cpp
  AApplication.h
  ABINKMoviePlayer.cpp
  ABINKMoviePlayer.h
  ADummyTask.cpp
  ADummyTask.h
  AFrontEndMainMenuState.cpp
  AFrontEndMainMenuState.h
  AFrontEndSplashState.cpp
  AFrontEndSplashState.h
  AFrontEndState.cpp
  AFrontEndState.h
  AGUIGameHUD.h
  AGUIMatLibPicture.cpp
  AGUIMatLibPicture.h
  AGUISystem.cpp
  AGUISystem.h
  AGUITempAudioContext.cpp
  AGUITempAudioContext.h
  AGUITempSoundFactory.cpp
  AGUITempSoundFactory.h
  AGUITextureFactory.cpp
  AGUITextureFactory.h
  AInputHandler.cpp
  AInputHandler.h
  AMaterialLibraryFiles.cpp
  AMaterialLibraryFiles.h
  AMoviePlayer.h
  AMusicManager.cpp
  AMusicManager.h
  AOptionLogic.cpp
  AOptionLogic.h
  AParticleSystem.cpp
  AParticleSystem.h
  ARenderer.cpp
  ARenderer.h
  ARootState.cpp
  ARootState.h
  ARootStateController.cpp
  ARootStateController.h
  ARootTask.cpp
  ARootTask.h
  ASoundManager.cpp
  ASoundManager.h
  ASystemTasks.cpp
  ASystemTasks.h
  AWeatherManager.cpp
  AWeatherManager.h
  BinkApi.h
  CrashHandler.cpp
  CrashHandler.h
  FmodApi.h
  main.cpp
  Memory.cpp
)
# Like SimJP.exe, jpog.exe links the engine modules it uses directly (our kernel DLL replaces the
# original TKernelInterface.dll at run time) and imports their data explicitly.
target_link_libraries(jpog PRIVATE jpog_common original::TKernelInterface original::TApplication original::TRenderInterface
                                   original::TRenderD3DInterface original::TGuiInterface original::TInputInterface original::TTerrainInterface original::PGUIRenderer original::PGUICore
                                   original::PPropertyParser original::binkw32 original::fmod
                                   dbghelp dsound)
target_compile_definitions(jpog PRIVATE JPOG_IMPORT_ENGINE_DATA JPOG_IMPORT_PPROPERTYPARSER_DATA)

# The engine loads its modules, shaders and data relative to the working directory, so the game
# runs from the local game copy (gitignored). Copy the exe there after each build when it exists.
if(EXISTS "${JPOG_GAME_DIR}/TKernelInterface.dll")
  add_custom_command(TARGET jpog POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:jpog>" "${JPOG_GAME_DIR}/jpog.exe"
    COMMENT "Copying jpog.exe to ${JPOG_GAME_DIR}")
endif()
