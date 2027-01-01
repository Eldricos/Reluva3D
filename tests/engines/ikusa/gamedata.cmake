# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Galaxy Angel's engine test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/ikusa/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/ikusa/games/galaxyangel/TESTING.md.
#
# The game's folder (an import or an install, the one holding GA.exe) comes
# from the environment variable named by GAME_ENV (RELUVA_GALAXYANGEL), or
# the launcher's entry for it; its CDs, for the import step, from
# RELUVA_GALAXYANGEL_CDS: a folder holding all four, each a folder or an
# image. A step without what it needs is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   files    every file read whole and matched with its MD5 (ikusa check)
#   import   the game imported from its CDs, with each set of movies
#            (import), and every file of both checked the same way
#   data     every entry of the archives read and decoded (archives), and
#            the lists of scenes, movies and battles (scenes, movies,
#            battles)
#   films    every movie decoded, its pictures and sound (films)
#   viewer   each of the data viewer's pages, a few keys pressed (page)
#   story    the game run on a fixed clock from a new save folder (run
#            -fixed-clock): a new game from the title screen, its two
#            movies, its prologue and its first conversation clicked
#            through, a frame kept every 200, and the saved game it writes
#   opening  the publisher's logo and a new game's first movie played
#            whole, and the start of its second
#   sound    the settings' volumes: voices, effects and music each at their
#            quietest and loudest, the samples they play heard
#   screens  the title screen's others: the settings, the saved games, and
#            the way out, said yes to, which ends the program
#   battle   a new game clicked through its story to the first battle,
#            which the ships win by themselves, and on into the story: a
#            frame kept every 500
#   saves    the game played by itself (run -play) from a scene to the page
#            between parts, saved there, settings changed, the saved game
#            loaded; then run again, its settings looked at
#   continue a saved game gone on with as Continue Game does it (run
#            -continue), from the list's first row and its last, and from a
#            row with none, which says so
#   orders   chapter 5's first battle, played by itself with orders: special
#            attacks and repairs, till it's won, and on to the ship's map
#   endings  each pilot's ending, and the one without, played by itself
#            from the last battle's end to the title screen; and the album
#            that an ending adds to it
# The steps from films on, but for the viewer, are of the 640 x 480 movies,
# and skipped with the others.
# A command that fails fails the step. What each prints (paths taken out)
# is checksummed, with a summary line, into a record, with a checksum of
# each frame kept, file saved and run's sound (a wave, run -wav):
# tests/engines/ikusa/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far:
# japanese-1.00 (made on Linux).
#
# Environment: RELUVA_GALAXYANGEL, RELUVA_GALAXYANGEL_CDS; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")

# The game run on a fixed clock, from its first movie (the publisher's logo), to frame `until`, or its end, with `ARGN`
# for its clicks and the frames kept, from a new save folder; its record's
# lines begin with `name`. Where `saves_from` names an earlier game of the step,
# it starts with what that one saved.
function(record_game name until)
    set(dir "${OUTPUT}/${STEP}/${name}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}")
    if(saves_from)
        file(COPY "${OUTPUT}/${STEP}/${saves_from}/written" DESTINATION "${dir}")
    endif()
    record_run(${name} "(after|stopped at frame) [0-9]+" ikusa run "${game_dir}" -fixed-clock 200000 -until ${until}
               -save "${dir}/written" -shots "${dir}/shots" -wav "${dir}/sound.wav" ${ARGN})
    file(GLOB_RECURSE files RELATIVE "${dir}" "${dir}/written/*" "${dir}/shots/*")
    list(SORT files)
    foreach(file IN LISTS files)
        record_file("${name}/${file}" "${dir}/${file}")
    endforeach()
    record_file("${name}/sound.wav" "${dir}/sound.wav")
    set(record "${record}" PARENT_SCOPE)
endfunction()

# Clicks the logo away: the title screen follows, its buttons there by frame 165.
set(past_logo -click 60@320,200)

if(STEP STREQUAL "import")
    set(game_dir "$ENV{${GAME_ENV}_CDS}")
    if(game_dir STREQUAL "")
        message("SKIPPED: set ${GAME_ENV}_CDS to a folder holding the game's four CDs to run this step")
        return()
    endif()
    file(REAL_PATH "${game_dir}" game_dir)
    set(release "Galaxy Angel (Japanese 1.00) (ja, windows)")
    foreach(movies IN ITEMS 1 2)
        set(into "${OUTPUT}/import")
        file(REMOVE_RECURSE "${into}")
        run_tool(out import "${game_dir}" "${into}" --choose ${movies})
        # Where each file came from isn't kept, as the CDs may be folders or
        # images, nor how far the copying had got.
        string(REGEX REPLACE " +<- [^\n]*" "" out "${out}")
        string(REGEX REPLACE "  [0-9]+%\n" "" out "${out}")
        string(REGEX MATCH "[0-9]+ files, [0-9.]+ MB" size "${out}")
        string(SHA256 sum "${out}")
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}import, movies ${movies}: ${sum} | ${size}\n")
        record_run("check, movies ${movies}" "whole" ikusa check "${into}")
        file(REMOVE_RECURSE "${into}")
    endforeach()
else()
    gamedata_begin("the one holding GA.exe")
    run_tool(detected detect "${game_dir}")
    string(REGEX MATCH "ikusa/${GAME}: ([^\n]*)" found "${detected}")
    if(NOT found)
        message(FATAL_ERROR "The game isn't found in ${game_dir}:\n${detected}")
    endif()
    set(release "${CMAKE_MATCH_1}")
    # This movie is 86 MB, or 26 of the smaller set.
    set(smaller_movies FALSE)
    if(EXISTS "${game_dir}/Dat/gadat101.pak")
        file(SIZE "${game_dir}/Dat/gadat101.pak" size)
        if(size LESS 50000000)
            set(smaller_movies TRUE)
        endif()
    endif()
    if(STEP STREQUAL "release")
        set(record "${record}release: ${release}\n")
    elseif(STEP STREQUAL "files")
        record_run(files "whole" ikusa check "${game_dir}")
    elseif(STEP STREQUAL "data")
        record_run(archives "every entry read whole" ikusa archives "${game_dir}")
        record_run(scenes "[0-9]+ scenes" ikusa scenes "${game_dir}")
        record_run(movies "[0-9]+ movies" ikusa movies "${game_dir}")
        record_run(battles "[0-9]+ battles" ikusa battles "${game_dir}")
    elseif(STEP MATCHES "^(films|story|opening|sound|screens|saves|continue|orders|endings)$" AND smaller_movies)
        message("SKIPPED: this step's record is of the 640 x 480 movies, and the game has the smaller ones")
        return()
    elseif(STEP STREQUAL "films")
        record_run(films "every movie decoded whole" ikusa films "${game_dir}")
    elseif(STEP STREQUAL "viewer")
        set(dir "${OUTPUT}/${STEP}")
        file(MAKE_DIRECTORY "${dir}")
        foreach(page scenes movies battles pictures animations sounds scripts tables models)
            record_run(${page} "Galaxy Angel" ikusa page "${game_dir}" ${page} "${dir}/${page}.png" pgdn down down right)
            record_file("${page}.png" "${dir}/${page}.png")
        endforeach()
    elseif(STEP STREQUAL "story")
        # A new game, then a click every 60 frames, past its movies, the
        # prologue's pages and the conversation's.
        set(clicks ${past_logo} -click 165@320,290)
        foreach(frame RANGE 300 2700 60)
            list(APPEND clicks -click ${frame}@320,400)
        endforeach()
        record_game(story 2700 -every 200 ${clicks})
    elseif(STEP STREQUAL "opening")
        record_game(opening 3200 -every 400 -click 220@320,290)
    elseif(STEP STREQUAL "sound")
        # On the settings screen: the music muted; voices, then effects, at
        # their quietest and loudest; then the music at each.
        record_game(volumes 1365 -every 1365 ${past_logo} -click 165@320,365 -click 465@280,337 -click 545@387,373
                    -click 705@519,373 -click 865@387,409 -click 945@519,409 -click 1025@387,337 -click 1185@519,337)
    elseif(STEP STREQUAL "screens")
        record_game(settings 365 -every 365 ${past_logo} -click 165@320,365)
        record_game(saved 365 -every 365 ${past_logo} -click 165@320,327)
        record_game(quit 965 -every 200 ${past_logo} -click 165@320,403 -click 365@260,247)
    elseif(STEP STREQUAL "battle")
        # Through the story, taking the first of its choices, to the page
        # with the saved games; on from there, answering yes; through the
        # rest, answering no to being taught; then the battle left to run.
        set(clicks ${past_logo} -click 165@320,290)
        foreach(frame RANGE 300 6756 24)
            math(EXPR next "${frame} + 12")
            list(APPEND clicks -click ${frame}@320,400 -click ${next}@320,170)
        endforeach()
        list(APPEND clicks -click 6840@534,445 -click 6880@260,247)
        foreach(frame RANGE 7000 11296 24)
            math(EXPR next "${frame} + 12")
            list(APPEND clicks -click ${frame}@320,219 -click ${next}@320,400)
        endforeach()
        record_game(battle 19000 -every 500 ${clicks})
    elseif(STEP STREQUAL "saves")
        # Its fifth place saved to; the text's speed and the screen's effects
        # changed; the fifth place loaded.
        record_game(saved 2600 -every 100 -sketch -play 1 -play-until 1500 -from 104 -click 1700@540,330
                    -click 1780@320,200 -click 1850@260,247 -click 1930@525,452 -click 2010@540,366 -click 2110@527,79
                    -click 2140@389,150 -click 2170@379,456 -click 2260@540,293 -click 2340@320,205
                    -click 2410@260,247)
        set(saves_from saved)
        record_game(again 365 -every 365 ${past_logo} -click 165@320,365)
    elseif(STEP STREQUAL "continue")
        record_game(made 2 -every 2 -play 1 -from 104)
        set(written "${OUTPUT}/${STEP}/made/written/save")
        file(COPY_FILE "${written}/ga01.sav" "${written}/ga11.sav")
        set(saves_from made)
        record_game(first 900 -every 300 -continue 1)
        record_game(last 900 -every 300 -continue 11)
        record_game(none 1200 -every 1200 -continue 5)
    elseif(STEP STREQUAL "orders")
        record_game(orders 14000 -every 500 -sketch -play 1 -from 522)
    elseif(STEP STREQUAL "endings")
        # The pilot is one of five flags, and their ending another.
        foreach(pilot RANGE 1 5)
            record_game(pilot${pilot} 13500 -every 500 -sketch -play 1 -from 1111 -flag 79${pilot} -flag 1350)
        endforeach()
        record_game(common 9400 -every 500 -sketch -play 1 -from 1111 -flag 791)
        set(saves_from pilot1)
        record_game(album 1000 -every 200 ${past_logo} -click 300@320,385 -click 420@260,443 -click 500@65,200
                    -click 700@120,160)
    else()
        message(FATAL_ERROR "Unknown step ${STEP}")
    endif()
endif()

if(release MATCHES "^Galaxy Angel \\(Japanese 1\\.00\\)")
    gamedata_end("${release}" "japanese-1.00")
else()
    gamedata_end("${release}" "unknown-release")
endif()
