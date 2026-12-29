cmake_minimum_required(VERSION 3.28)
project(LastBullet VERSION 3.5.1 LANGUAGES C CXX)
include(FetchContent)
include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(BUILD_SHARED_LIBS OFF)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
option(LB_CLIENT "Build the graphical game" ON)

# Keep simulation rounding consistent with x86-64, including Bullet on Apple Silicon.
if(APPLE)
    add_compile_options("$<$<COMPILE_LANG_AND_ID:CXX,AppleClang,Clang>:-ffp-contract=off>")
endif()

# ----------------------------------------------------------- dependencies --
FetchContent_Declare(enet
    URL https://codeload.github.com/lsalzman/enet/tar.gz/refs/tags/v1.3.18
    URL_HASH SHA256=28603C895F9ED24A846478180EE72C7376B39B4BB1287B73877E5EAE7D96B0DD
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(enet)
target_include_directories(enet PUBLIC ${enet_SOURCE_DIR}/include)

FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(json)

# Character motion uses BulletCollision. The client also simulates articulated
# bodies with BulletDynamics, independently of the authoritative motor.
FetchContent_Declare(bullet
    URL https://codeload.github.com/bulletphysics/bullet3/tar.gz/refs/tags/3.25
    URL_HASH SHA256=C45AFB6399E3F68036DDB641C6BF6F552BF332D5AB6BE62F7E6C54EDA05CEB77
    SOURCE_SUBDIR no-top-level-project)
FetchContent_MakeAvailable(bullet)
set(BULLET_PHYSICS_SOURCE_DIR ${bullet_SOURCE_DIR})
set(BULLET_VERSION 3.25)
foreach(lib LinearMath BulletCollision BulletDynamics)
    add_subdirectory(${bullet_SOURCE_DIR}/src/${lib} ${bullet_BINARY_DIR}/${lib} EXCLUDE_FROM_ALL)
endforeach()

function(lb_warnings target)
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
    endif()
    if(MINGW)
        target_link_options(${target} PRIVATE -static)
    endif()
endfunction()

if(WIN32)
    enable_language(RC)
    # An optional third argument names another target's icon.
    function(lb_resources target description)
        set(resource "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
        set(art ${target})
        if(ARGC GREATER 2)
            set(art ${ARGV2})
        endif()
        set(icon "${CMAKE_CURRENT_SOURCE_DIR}/art/icons/${art}.ico")
        configure_file(src/windows.rc.in "${resource}" @ONLY)
        set_property(SOURCE "${resource}" PROPERTY OBJECT_DEPENDS
            "${icon}" "${CMAKE_CURRENT_SOURCE_DIR}/src/windows.manifest")
        target_sources(${target} PRIVATE "${resource}")
    endfunction()
endif()

# --------------------------------------------------------------- modules --
# Runtime: foundational utilities independent of gameplay.
add_library(lb_runtime STATIC
    src/runtime/ecs/entity.hpp
    src/runtime/ecs/entity_pool.hpp
    src/runtime/ecs/entity_pool.cpp
    src/runtime/ecs/component_pool.hpp
    src/runtime/ecs/registry.hpp
    src/runtime/graphics/body_instance.hpp
    src/runtime/graphics/model_batch.hpp
)
target_include_directories(lb_runtime PUBLIC src)
lb_warnings(lb_runtime)

# Client-side effects that can run without a graphics context.
add_library(lb_presentation STATIC EXCLUDE_FROM_ALL
    src/presentation/world.hpp
    src/presentation/world.cpp
    src/presentation/casings.cpp
    src/presentation/bodies.cpp
)
target_link_libraries(lb_presentation PUBLIC lb_runtime)
lb_warnings(lb_presentation)

# sim: map, physics, weapons, match rules. Headless and deterministic.
add_library(lb_sim STATIC src/sim/map.cpp src/sim/physics.cpp src/sim/world.cpp src/sim/heist.cpp src/sim/kit.cpp src/sim/demolition.cpp
    src/sim/structure.cpp src/sim/solver.cpp src/sim/proving.cpp)
target_include_directories(lb_sim PUBLIC src)
target_include_directories(lb_sim SYSTEM PRIVATE ${bullet_SOURCE_DIR}/src)
target_link_libraries(lb_sim PRIVATE BulletDynamics BulletCollision LinearMath nlohmann_json::nlohmann_json)
lb_warnings(lb_sim)

# The dedicated server never has to simulate or broadcast cosmetic bodies.
add_library(lb_ragdoll STATIC EXCLUDE_FROM_ALL src/sim/ragdoll.cpp)
target_link_libraries(lb_ragdoll PUBLIC lb_sim PRIVATE BulletDynamics BulletCollision LinearMath)
target_include_directories(lb_ragdoll SYSTEM PRIVATE ${bullet_SOURCE_DIR}/src)
lb_warnings(lb_ragdoll)

# ai: fuzzy logic, navigation and the bots' state machine.
add_library(lb_ai STATIC src/ai/fuzzy.cpp src/ai/navigation.cpp src/ai/ruins.cpp src/ai/bot.cpp)
target_link_libraries(lb_ai PUBLIC lb_sim)
lb_warnings(lb_ai)

# net: wire protocol and ENet transport.
add_library(lb_net STATIC src/net/protocol.cpp src/net/transport.cpp)
target_link_libraries(lb_net PUBLIC lb_sim PRIVATE enet)
lb_warnings(lb_net)

# game: sessions (local host with bots, remote client with prediction).
add_library(lb_game STATIC src/game/session.cpp src/game/interpolation.cpp)
target_link_libraries(lb_game PUBLIC lb_ai lb_net)
lb_warnings(lb_game)

add_executable(LastBulletServer src/server/main.cpp)
target_link_libraries(LastBulletServer PRIVATE lb_game)
lb_warnings(LastBulletServer)
if(WIN32)
    lb_resources(LastBulletServer "LastBullet - Servidor dedicado")
endif()
install(TARGETS LastBulletServer DESTINATION .)
install(FILES art/vertice/vertice.json DESTINATION art/vertice)
install(FILES art/distrito/distrito.json DESTINATION art/distrito)
install(FILES art/haneul/haneul.json DESTINATION art/haneul)

if(LB_CLIENT)
    FetchContent_Declare(raylib
        URL https://codeload.github.com/raysan5/raylib/tar.gz/refs/tags/6.2
        URL_HASH SHA256=DF7A13129B1BEC9E73A6962EFFF170BEBA310EE6EAB8F94CD000B7316B4DB5EE
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(raylib)
    target_compile_definitions(raylib PRIVATE SUPPORT_FILEFORMAT_JPG=1 SUPPORT_FILEFORMAT_MP3=1)

    add_executable(LastBulletCompareImages EXCLUDE_FROM_ALL tools/compare_images.cpp)
    target_link_libraries(LastBulletCompareImages PRIVATE raylib)
    lb_warnings(LastBulletCompareImages)

    add_library(lb_animation STATIC src/client/assets.cpp src/client/motion.cpp src/client/pilot.cpp src/client/outfit.cpp
        src/client/skeleton.cpp src/client/bodymotion.cpp src/client/viewmodel.cpp)
    target_link_libraries(lb_animation PUBLIC lb_sim raylib PRIVATE nlohmann_json::nlohmann_json)
    target_include_directories(lb_animation SYSTEM PUBLIC ${raylib_SOURCE_DIR}/src)
    lb_warnings(lb_animation)

    file(GLOB client_sources CONFIGURE_DEPENDS src/client/*.cpp)
    list(FILTER client_sources EXCLUDE REGEX "/(assets|motion|bodymotion|pilot|outfit|skeleton|viewmodel|main)\\.cpp$")
    add_library(lb_client STATIC ${client_sources})
    target_compile_definitions(lb_client PRIVATE LB_VERSION="${PROJECT_VERSION}")
    target_link_libraries(lb_client PUBLIC lb_game lb_ragdoll lb_animation lb_presentation nlohmann_json::nlohmann_json)
    lb_warnings(lb_client)
    add_executable(LastBullet WIN32 src/client/main.cpp)
    target_link_libraries(LastBullet PRIVATE lb_client)
    lb_warnings(LastBullet)
    # The training range: the same game, started on its own stretch of the
    # district with every weapon and the builds' animations.
    add_executable(LastBulletRange WIN32 src/client/main.cpp)
    target_compile_definitions(LastBulletRange PRIVATE LB_RANGE)
    target_link_libraries(LastBulletRange PRIVATE lb_client)
    lb_warnings(LastBulletRange)
    # The demolition test: a yard and one building that can be brought down.
    add_executable(LastBulletDemolition WIN32 src/client/main.cpp)
    target_compile_definitions(LastBulletDemolition PRIVATE LB_PROVING)
    target_link_libraries(LastBulletDemolition PRIVATE lb_client)
    lb_warnings(LastBulletDemolition)
    # A walk through Haneul, with nobody else in it.
    add_executable(LastBulletMaqueta WIN32 src/client/main.cpp)
    target_compile_definitions(LastBulletMaqueta PRIVATE LB_MAQUETTE)
    target_link_libraries(LastBulletMaqueta PRIVATE lb_client)
    lb_warnings(LastBulletMaqueta)
    install(TARGETS LastBullet LastBulletRange LastBulletDemolition DESTINATION .)
    if(WIN32)
        lb_resources(LastBullet "LastBullet")
        lb_resources(LastBulletRange "LastBullet - Campo de pruebas" LastBullet)
        lb_resources(LastBulletDemolition "LastBullet - Zona de demolicion" LastBullet)
        lb_resources(LastBulletMaqueta "LastBullet - Recorrido por Haneul" LastBullet)
        install(FILES scripts/portable.txt DESTINATION .)
    else()
        install(FILES art/icons/LastBullet.png DESTINATION art/icons)
    endif()
    # The maps, the weapons and the imported props; the hosts and the stands.
    install(DIRECTORY art/landing art/vertice art/distrito art/haneul art/arsenal art/equipment art/fp art/outfits art/anim art/props art/trees DESTINATION art
            FILES_MATCHING PATTERN "*.glb")
    # Haneul besides: its materials, its sky, the light in it and where things go.
    install(DIRECTORY art/haneul DESTINATION art
            FILES_MATCHING PATTERN "*.jpg" PATTERN "*.png" PATTERN "*.env" PATTERN "*.bin" PATTERN "*.json")
    # The clothes' skeletons and the clips that move them (tools/rig_outfits.py).
    install(DIRECTORY art/outfits art/anim art/fp art/tp DESTINATION art FILES_MATCHING PATTERN "*.json" PATTERN "*.bin")
    # Their cloth (tools/personajes), and the credit the captured motion asks for.
    install(DIRECTORY art/outfits art/tp DESTINATION art FILES_MATCHING PATTERN "*.wear" PATTERN "*.png" PATTERN "LICENCIA.txt")
    install(DIRECTORY art/sounds DESTINATION art FILES_MATCHING PATTERN "*.wav")
    install(DIRECTORY art/orbit DESTINATION art FILES_MATCHING PATTERN "*.jpg" PATTERN "CREDITOS.txt")
    install(FILES ${raylib_SOURCE_DIR}/LICENSE DESTINATION licenses RENAME raylib.txt)
    install(FILES ${raylib_SOURCE_DIR}/src/external/glfw/LICENSE.md DESTINATION licenses RENAME glfw.txt)
endif()

# Fits the colliders of the imported props to their meshes (V-HACD, part of
# Bullet's sources). The files are kept in the repository; each build
# fits again only the models whose bytes changed, so a new or edited model
# never needs a hand-made box.
file(GLOB vhacd_sources ${bullet_SOURCE_DIR}/Extras/VHACD/src/*.cpp)
add_library(lb_vhacd STATIC EXCLUDE_FROM_ALL ${vhacd_sources})
target_include_directories(lb_vhacd SYSTEM PUBLIC ${bullet_SOURCE_DIR}/Extras/VHACD/inc
                                                  ${bullet_SOURCE_DIR}/Extras/VHACD/public)
target_include_directories(lb_vhacd SYSTEM PRIVATE ${bullet_SOURCE_DIR}/src)
target_link_libraries(lb_vhacd PRIVATE LinearMath)
target_compile_options(lb_vhacd PRIVATE -w)
add_executable(LastBulletColliders tools/bake_colliders.cpp)
target_link_libraries(LastBulletColliders PRIVATE lb_vhacd nlohmann_json::nlohmann_json)
lb_warnings(LastBulletColliders)
file(GLOB prop_models CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/art/props/*.glb
                                         ${CMAKE_CURRENT_SOURCE_DIR}/art/trees/*.glb)
add_custom_target(colliders ALL
    COMMAND LastBulletColliders art/colliders art/props art/trees
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    DEPENDS ${prop_models}
    COMMENT "Fitting the colliders of art/props and art/trees")
install(DIRECTORY art/colliders DESTINATION art FILES_MATCHING PATTERN "*.json")

# Bakes the 191 OBJ frames of the original soldier into one binary file.
add_executable(LastBulletBake tools/bake_character.cpp)
target_link_libraries(LastBulletBake PRIVATE nlohmann_json::nlohmann_json)
lb_warnings(LastBulletBake)

if(CMAKE_HOST_APPLE OR CMAKE_HOST_WIN32)
    set(LB_MEDIA_DIR "" CACHE PATH "Local 2017 media directory (leave empty to fetch it)")
    if(CMAKE_HOST_WIN32)
        set(import_media powershell.exe -NoProfile -File scripts/import-media.ps1 -Baker)
    else()
        set(import_media /bin/bash scripts/import-media.sh -Baker)
    endif()
    set(media_args)
    if(LB_MEDIA_DIR)
        list(APPEND media_args -Media "${LB_MEDIA_DIR}")
    endif()
    add_custom_target(prepare-assets
        COMMAND ${import_media} "$<TARGET_FILE:LastBulletBake>" ${media_args}
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Importing the original media and baking character animations"
        VERBATIM USES_TERMINAL)
endif()

if(BUILD_TESTING)
    add_executable(LastBulletECSTests tests/ecs.cpp)
    target_link_libraries(LastBulletECSTests PRIVATE lb_runtime)
    lb_warnings(LastBulletECSTests)
    add_test(NAME ecs COMMAND LastBulletECSTests)

    add_executable(LastBulletPresentationTests tests/presentation.cpp)
    target_link_libraries(LastBulletPresentationTests PRIVATE lb_presentation)
    lb_warnings(LastBulletPresentationTests)
    add_test(NAME presentation COMMAND LastBulletPresentationTests)

    add_executable(LastBulletFrameMeterTests tests/frame_meter.cpp)
    target_include_directories(LastBulletFrameMeterTests PRIVATE src)
    lb_warnings(LastBulletFrameMeterTests)
    add_test(NAME frame-meter COMMAND LastBulletFrameMeterTests)

    add_executable(LastBulletTests tests/tests.cpp)
    target_link_libraries(LastBulletTests PRIVATE lb_game lb_ragdoll)
    lb_warnings(LastBulletTests)
    add_test(NAME simulation COMMAND LastBulletTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    add_executable(LastBulletStructureTests tests/structure.cpp)
    target_link_libraries(LastBulletStructureTests PRIVATE lb_sim)
    lb_warnings(LastBulletStructureTests)
    add_test(NAME structure COMMAND LastBulletStructureTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    add_executable(LastBulletDistrictTests tests/district.cpp)
    target_link_libraries(LastBulletDistrictTests PRIVATE lb_sim)
    lb_warnings(LastBulletDistrictTests)
    add_executable(LastBulletCollapse tests/collapse_probe.cpp)
    target_link_libraries(LastBulletCollapse PRIVATE lb_sim)
    lb_warnings(LastBulletCollapse)
    add_test(NAME district COMMAND LastBulletDistrictTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    add_test(NAME haneul COMMAND LastBulletDistrictTests haneul WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    add_executable(LastBulletLobbyTests tests/lobby.cpp)
    target_link_libraries(LastBulletLobbyTests PRIVATE lb_game)
    lb_warnings(LastBulletLobbyTests)
    add_test(NAME full-lobby COMMAND LastBulletLobbyTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    add_executable(LastBulletArenaTests tests/arena.cpp)
    target_link_libraries(LastBulletArenaTests PRIVATE lb_game lb_ragdoll)
    lb_warnings(LastBulletArenaTests)
    add_test(NAME vertical-arena COMMAND LastBulletArenaTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    add_executable(LastBulletNavigationTests tests/navigation.cpp)
    target_link_libraries(LastBulletNavigationTests PRIVATE lb_ai)
    lb_warnings(LastBulletNavigationTests)
    add_test(NAME bot-routes COMMAND LastBulletNavigationTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    add_executable(LastBulletInterpolationTests tests/interpolation.cpp)
    target_link_libraries(LastBulletInterpolationTests PRIVATE lb_game)
    lb_warnings(LastBulletInterpolationTests)
    add_test(NAME smooth-motion COMMAND LastBulletInterpolationTests)
    add_executable(LastBulletHeistTests tests/heist.cpp)
    target_link_libraries(LastBulletHeistTests PRIVATE lb_game lb_ragdoll nlohmann_json::nlohmann_json)
    lb_warnings(LastBulletHeistTests)
    # In shares that do not depend on each other, so that they run side by side.
    foreach(part RANGE 0 6)
        if(NOT part EQUAL 5)
            add_test(NAME heist-${part} COMMAND LastBulletHeistTests part ${part} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        endif()
    endforeach()
    foreach(part 0 4 6)
        add_test(NAME haneul-${part} COMMAND LastBulletHeistTests haneul part ${part} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    endforeach()
    foreach(difficulty RANGE 0 3)
        add_test(NAME heist-match-${difficulty} COMMAND LastBulletHeistTests part 5 ${difficulty}
                 WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    endforeach()
    add_test(NAME dedicated-server COMMAND LastBulletServer --ticks 600 --port 39611
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
    if(LB_CLIENT)
        add_executable(LastBulletWeaponPresentationTests tests/weapon_presentation.cpp)
        target_link_libraries(LastBulletWeaponPresentationTests PRIVATE lb_client)
        lb_warnings(LastBulletWeaponPresentationTests)
        add_test(NAME weapon-presentation COMMAND LastBulletWeaponPresentationTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_executable(LastBulletMotionTests tests/motion.cpp)
        target_link_libraries(LastBulletMotionTests PRIVATE lb_animation)
        lb_warnings(LastBulletMotionTests)
        add_test(NAME pilot-motion COMMAND LastBulletMotionTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_executable(LastBulletFirstPersonTests tests/firstperson.cpp)
        target_link_libraries(LastBulletFirstPersonTests PRIVATE lb_animation)
        lb_warnings(LastBulletFirstPersonTests)
        add_test(NAME first-person COMMAND LastBulletFirstPersonTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_executable(LastBulletBodyTests tests/body.cpp)
        target_link_libraries(LastBulletBodyTests PRIVATE lb_animation)
        lb_warnings(LastBulletBodyTests)
        add_test(NAME body-motion COMMAND LastBulletBodyTests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_test(NAME graphics COMMAND LastBullet --smoke WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_test(NAME graphics-vertice COMMAND LastBullet --smoke --map vertice WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_test(NAME graphics-distrito COMMAND LastBullet --smoke --map distrito WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_test(NAME graphics-haneul COMMAND LastBullet --smoke --map haneul WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(graphics graphics-vertice graphics-distrito graphics-haneul PROPERTIES TIMEOUT 60)
    endif()
endif()

# A development tree can also contain earlier skin experiments, source
# paths and unused textures. Only ship the runtime catalog and its files.
install(FILES assets/maps/landing.json DESTINATION assets/maps)
if(LB_CLIENT)
    install(FILES assets/models.json DESTINATION assets)
    install(DIRECTORY assets/characters assets/items assets/props assets/weapons DESTINATION assets
        FILES_MATCHING PATTERN "*.lbanim" PATTERN "*.obj" PATTERN "*.mtl")
    install(DIRECTORY assets/sounds DESTINATION assets FILES_MATCHING PATTERN "*.mp3" PATTERN "*.wav")
    install(DIRECTORY assets/ui DESTINATION assets
        FILES_MATCHING PATTERN "*.ttf" PATTERN "LastBullet*.png" PATTERN "sniper.png" PATTERN "License*.txt")
    # import-media runs after compilation, so read its catalog at install
    # time. Its texture filenames are sanitised, flat PNG and JPEG names.
    install(CODE "set(game_assets [==[${CMAKE_CURRENT_SOURCE_DIR}/assets]==])")
    install(CODE [[
        file(READ "${game_assets}/models.json" catalog)
        string(REGEX MATCHALL "textures/[A-Za-z0-9_.-]+[.](jpg|png)" textures "${catalog}")
        if(NOT textures)
            message(FATAL_ERROR "No textures found in assets/models.json")
        endif()
        list(REMOVE_DUPLICATES textures)
        list(TRANSFORM textures PREPEND "${game_assets}/")
        file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/assets/textures" TYPE FILE FILES ${textures})
    ]])
endif()
install(FILES ${bullet_SOURCE_DIR}/LICENSE.txt DESTINATION licenses RENAME bullet.txt)
install(FILES ${enet_SOURCE_DIR}/LICENSE DESTINATION licenses RENAME enet.txt)
install(FILES ${json_SOURCE_DIR}/LICENSE.MIT DESTINATION licenses RENAME nlohmann-json.txt)
install(FILES README.md LEEME.txt DESTINATION .)
