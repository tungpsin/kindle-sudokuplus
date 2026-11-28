-- Reference oracle: prints canonical JSON for the engine primitives.
--
-- This script runs the *Lua* implementation vendored from the KOReader
-- plugin (tests/reference/lua). The native app prints the same JSON from its
-- C++ port; scripts/parity.sh diffs the two streams, so every behavioural
-- difference between the port and the original shows up as a failing diff.
--
-- Usage: luajit tests/reference/tools/oracle.lua <mode> <cases-file>
--
-- Modes:
--   prng       case: <seed>
--   board      case: <puzzle>
--   masks      case: <puzzle>
--   candidates case: <puzzle>

local script_dir = (arg[0] or ""):match("^(.*)/[^/]+$") or "."
-- tests/reference/tools -> tests/reference/lua holds the vendored modules.
package.path = script_dir .. "/../lua/?.lua;" .. package.path

local json = require("sudokuplus.json")
local prng = require("sudokuplus.core.prng")
local board = require("sudokuplus.core.board")
local masks = require("sudokuplus.core.masks")
local candidates = require("sudokuplus.core.candidates")
local solver = require("sudokuplus.core.solver")
local solve_path = require("sudokuplus.core.solve_path")
local exact_search = require("sudokuplus.core.exact_search")
local flags = require("sudokuplus.core.techniques.flags")
local generator = require("sudokuplus.core.generator")
local hints = require("sudokuplus.core.hints")
local game = require("sudokuplus.game")
local stats = require("sudokuplus.stats")

local mode = arg[1]
local cases_file = arg[2]

if not mode or not cases_file then
    io.stderr:write("usage: oracle.lua <mode> <cases-file>\n")
    os.exit(2)
end

local function read_cases(path)
    local cases = {}
    for line in io.lines(path) do
        line = line:gsub("\r", "")
        local trimmed = line:match("^%s*(.-)%s*$")
        if trimmed ~= "" and trimmed:sub(1, 1) ~= "#" then
            cases[#cases + 1] = trimmed
        end
    end
    return cases
end

local function emit(value)
    local encoded = json.encode(value)
    if not encoded then
        io.stderr:write("oracle: cannot encode result\n")
        os.exit(1)
    end
    io.write(encoded, "\n")
end

local function masks_for(puzzle)
    local m = masks.new()
    for i = 1, 81 do
        local value = puzzle[i]
        if value ~= 0 then
            masks.add_number(m, math.floor((i - 1) / 9), (i - 1) % 9, value)
        end
    end
    return m
end

local function candidates_for(puzzle, m)
    local grid = candidates.new()
    for r = 0, 8 do
        for col = 0, 8 do
            if puzzle[r * 9 + col + 1] == 0 then
                candidates.set(grid, r, col, masks.compute_candidates_mask_for_cell(m, r, col))
            end
        end
    end
    return grid
end

for _, case in ipairs(read_cases(cases_file)) do
    if mode == "prng" then
        local seed = tonumber(case)
        local rng = prng.new(seed)
        local next_values = {}
        for _ = 1, 20 do
            next_values[#next_values + 1] = rng:next()
        end
        local ints = {}
        for _ = 1, 20 do
            ints[#ints + 1] = rng:int(9)
        end
        local list = { 1, 2, 3, 4, 5, 6, 7, 8, 9 }
        rng:shuffle(list)
        emit({ case = "prng:" .. case, ints = ints, next = next_values, shuffle = list })
    elseif mode == "board" then
        local puzzle, err = board.from_string(case)
        if not puzzle then
            io.stderr:write("oracle: " .. tostring(err) .. "\n")
            os.exit(1)
        end
        emit({
            case = "board:" .. case,
            clues = board.count_clues(puzzle),
            roundtrip = board.to_string(puzzle),
        })
    elseif mode == "masks" then
        local puzzle, err = board.from_string(case)
        if not puzzle then
            io.stderr:write("oracle: " .. tostring(err) .. "\n")
            os.exit(1)
        end
        local m = masks_for(puzzle)
        emit({
            case = "masks:" .. case,
            box = m.box,
            col = m.col,
            row = m.row,
        })
    elseif mode == "candidates" then
        local puzzle, err = board.from_string(case)
        if not puzzle then
            io.stderr:write("oracle: " .. tostring(err) .. "\n")
            os.exit(1)
        end
        local m = masks_for(puzzle)
        local grid = candidates_for(puzzle, m)
        local rows = {}
        for r = 1, 9 do
            rows[r] = {}
            for col = 1, 9 do
                rows[r][col] = grid[r][col]
            end
        end
        emit({
            case = "candidates:" .. case,
            grid = rows,
        })
    elseif mode == "solve" then
        local puzzle, err = board.from_string(case)
        if not puzzle then
            io.stderr:write("oracle: " .. tostring(err) .. "\n")
            os.exit(1)
        end
        local state = solver.new(puzzle)
        -- The count is capped at two: a full count of a board with many
        -- solutions would never finish.
        local count = state:count_solutions(2)
        local solutions = state:solve_until(1)
        local classification = {}
        local solution_board = ""
        if solutions[1] then
            classification = solve_path.classify(solutions[1].solve_path, { clues = board.count_clues(puzzle) })
            solution_board = board.to_string(solutions[1].board)
        else
            classification = solve_path.classify(solve_path.new(), { clues = board.count_clues(puzzle) })
        end
        emit({
            case = "solve:" .. case,
            classification = classification,
            count = count,
            solution = solution_board,
        })
    elseif mode == "exact" then
        local puzzle_text, solution_text, row_text, col_text =
            case:match("^(%S+)%s+(%S+)%s+(%d+)%s+(%d+)$")
        if not puzzle_text then
            io.stderr:write("oracle: malformed case: " .. case .. "\n")
            os.exit(1)
        end
        local puzzle, puzzle_err = board.from_string(puzzle_text)
        local solution, solution_err = board.from_string(solution_text)
        if not puzzle or not solution then
            io.stderr:write("oracle: " .. tostring(puzzle_err or solution_err) .. "\n")
            os.exit(1)
        end
        local workspace, ws_err = exact_search.new(puzzle, solution)
        if not workspace then
            io.stderr:write("oracle: " .. tostring(ws_err) .. "\n")
            os.exit(1)
        end
        local count = workspace:count_solutions(2)
        local nodes = workspace.search_nodes
        local alternative = workspace:has_alternative(tonumber(row_text), tonumber(col_text))
        emit({
            alternative = alternative,
            case = "exact:" .. puzzle_text,
            count = count,
            nodes = nodes,
        })
    elseif mode == "techniques" then
        local puzzle, err = board.from_string(case)
        if not puzzle then
            io.stderr:write("oracle: " .. tostring(err) .. "\n")
            os.exit(1)
        end
        local state, state_err = solver.new(puzzle, { techniques = flags.ALL })
        if not state then
            emit({
                case = "techniques:" .. case,
                error = state_err,
            })
        else
        local path = solve_path.new()
        state:propagate(path)
        local steps = {}
        for _, step in ipairs(path.steps) do
            steps[#steps + 1] = {
                col = step.col,
                deduction_id = step.deduction_id,
                flags = step.flags,
                row = step.row,
                step_number = step.step_number,
                type = step.type,
                value = step.value,
            }
        end
        emit({
            case = "techniques:" .. case,
            steps = steps,
        })
        end
    elseif mode == "generate" then
        local seed_text, difficulty = case:match("^(%d+)%s+(%S+)$")
        if not seed_text then
            io.stderr:write("oracle: malformed case: " .. case .. "\n")
            os.exit(1)
        end
        local seed = tonumber(seed_text)
        local metrics = generator.new_metrics()
        local options = {
            difficulty = difficulty,
            metrics = metrics,
            rng = prng.new(seed),
            seed = seed,
        }
        local game, err = generator.generate_game(options)
        if not game then
            emit({
                case = "generate:" .. seed_text .. ":" .. difficulty,
                error = err,
            })
        else
            emit({
                attempts = metrics.attempts.started,
                case = "generate:" .. seed_text .. ":" .. difficulty,
                classification_calls = metrics.classification.calls,
                clues = game.clues,
                difficulty = game.difficulty,
                puzzle = board.to_string(game.board),
                removals_accepted = metrics.removals.accepted,
                removals_tried = metrics.removals.tried,
                solution = board.to_string(game.solution),
                techniques = game.techniques,
                uniqueness_calls = metrics.uniqueness.calls,
                uniqueness_nodes = metrics.uniqueness.nodes,
            })
        end
    elseif mode == "hints" then
        local puzzle, err = board.from_string(case)
        if not puzzle then
            io.stderr:write("oracle: " .. tostring(err) .. "\n")
            os.exit(1)
        end
        local m, mask_err = solver.validate(puzzle)
        if not m then
            emit({
                case = "hints:" .. case,
                error = mask_err,
            })
        else
        local notes = {}
        for r = 1, 9 do
            notes[r] = {}
            for c = 1, 9 do
                if puzzle[r * 9 + c - 9] == 0 then
                    notes[r][c] = masks.compute_candidates_mask_for_cell(m, r - 1, c - 1)
                else
                    notes[r][c] = 0
                end
            end
        end
        local result, hint_err = hints.next({ board = puzzle, notes = notes, revision = 0 }, { techniques = flags.ALL })
        if not result then
            io.stderr:write("oracle: " .. tostring(hint_err) .. "\n")
            os.exit(1)
        end
        if result.status == "available" then
            emit({
                actions = result.actions,
                case = "hints:" .. case,
                hint_id = result.hint_id,
                pattern = result.pattern,
                status = result.status,
                technique = result.technique.id,
            })
        else
            emit({
                case = "hints:" .. case,
                reason = result.reason,
                status = result.status,
            })
        end
        end
    elseif mode == "game" then
        local puzzle_text, solution_text, difficulty, rest = case:match("^(%S+)%s+(%S+)%s+(%S+)%s*(.*)$")
        if not puzzle_text then
            io.stderr:write("oracle: malformed case: " .. case .. "\n")
            os.exit(1)
        end
        local puzzle, puzzle_err = board.from_string(puzzle_text)
        local solution, solution_err = board.from_string(solution_text)
        if not puzzle or not solution then
            io.stderr:write("oracle: " .. tostring(puzzle_err or solution_err) .. "\n")
            os.exit(1)
        end
        local instance, game_err = game.new({
            autofill_notes = true,
            difficulty = difficulty,
            now = function() return 1000 end,
            puzzle = puzzle,
            solution = solution,
        })
        if not instance then
            io.stderr:write("oracle: " .. tostring(game_err) .. "\n")
            os.exit(1)
        end
        local errors = {}
        for move in rest:gmatch("%S+") do
            local ok, failure
            local kind, row, col, value = move:match("^(%a+):(%d+):(%d+):?(%d*)$")
            local kind2, row2, col2 = move:match("^(%a+):(%d+):(%d+)$")
            if kind == "place" then
                ok, failure = instance:place(tonumber(row), tonumber(col), tonumber(value))
            elseif kind == "erase" or kind2 == "erase" then
                ok, failure = instance:erase(tonumber(row2), tonumber(col2))
            elseif kind == "note" then
                ok, failure = instance:toggle_note(tonumber(row), tonumber(col), tonumber(value))
            elseif kind == "clearnotes" then
                ok, failure = instance:clear_notes(tonumber(row2), tonumber(col2))
            elseif move == "undo" then
                ok, failure = instance:undo()
            elseif move == "redo" then
                ok, failure = instance:redo()
            elseif move == "check" then
                instance:check_for_errors()
                ok = true
            elseif move == "fillnotes" then
                ok, failure = instance:fill_all_notes()
            elseif move == "hint" then
                ok, failure = instance:hint()
            else
                failure = "unknown move: " .. move
                ok = false
            end
            if not ok then
                errors[#errors + 1] = { error = failure, move = move }
            end
        end
        local notes = {}
        for r = 1, 9 do
            notes[r] = {}
            for c = 1, 9 do
                notes[r][c] = instance:get_notes(r - 1, c - 1)
            end
        end
        emit({
            board = board.to_string(instance.board),
            can_redo = instance:can_redo(),
            can_undo = instance:can_undo(),
            case = "game:" .. puzzle_text,
            check_errors = instance:check_errors(),
            errors = errors,
            mistakes = instance:mistakes(),
            moves = instance:move_count(),
            notes = notes,
            revision = instance:revision(),
            started = instance:is_started(),
        })
    elseif mode == "save" then
        local puzzle_text, solution_text, difficulty, rest = case:match("^(%S+)%s+(%S+)%s+(%S+)%s*(.*)$")
        if not puzzle_text then
            io.stderr:write("oracle: malformed case: " .. case .. "\n")
            os.exit(1)
        end
        local puzzle = board.from_string(puzzle_text)
        local solution = board.from_string(solution_text)
        local instance = game.new({
            autofill_notes = true,
            difficulty = difficulty,
            id = 7,
            now = function() return 1000 end,
            puzzle = puzzle,
            seed = 4242,
            solution = solution,
        })
        if not instance then
            io.stderr:write("oracle: cannot create the game\n")
            os.exit(1)
        end
        for move in rest:gmatch("%S+") do
            local kind, row, col, value = move:match("^(%a+):(%d+):(%d+):?(%d*)$")
            local kind2, row2, col2 = move:match("^(%a+):(%d+):(%d+)$")
            if kind == "place" then
                instance:place(tonumber(row), tonumber(col), tonumber(value))
            elseif kind == "note" then
                instance:toggle_note(tonumber(row), tonumber(col), tonumber(value))
            elseif kind == "erase" or kind2 == "erase" then
                instance:erase(tonumber(row2), tonumber(col2))
            elseif move == "hint" then
                instance:hint()
            elseif move == "check" then
                instance:check_for_errors()
            elseif move == "fillnotes" then
                instance:fill_all_notes()
            end
        end
        local save = instance:serialize()
        -- The native app keeps the move history in a separate undo file, so
        -- its save carries no history: both sides drop the keys here.
        save.history = nil
        save.undo_ptr = nil
        emit({
            case = "save:" .. puzzle_text,
            save = save,
        })
    elseif mode == "stats" then
        local puzzle_text, solution_text, difficulty, rest = case:match("^(%S+)%s+(%S+)%s+(%S+)%s*(.*)$")
        if not puzzle_text then
            io.stderr:write("oracle: malformed case: " .. case .. "\n")
            os.exit(1)
        end
        local puzzle = board.from_string(puzzle_text)
        local solution = board.from_string(solution_text)
        local instance = game.new({
            autofill_notes = true,
            difficulty = difficulty,
            now = function() return 1000 end,
            puzzle = puzzle,
            solution = solution,
        })
        if not instance then
            io.stderr:write("oracle: cannot create the game\n")
            os.exit(1)
        end
        local log = stats.new()
        for move in rest:gmatch("%S+") do
            local kind, row, col, value = move:match("^(%a+):(%d+):(%d+):?(%d*)$")
            if kind == "place" then
                instance:place(tonumber(row), tonumber(col), tonumber(value))
            elseif move == "track" then
                local record = instance:started_record()
                record.id = stats.reserve_id(log)
                stats.track(log, record)
            elseif move == "finish" then
                local record = instance:finish()
                if record then
                    record.id = 1
                    stats.add(log, record)
                end
            end
        end
        emit({
            case = "stats:" .. puzzle_text,
            stats = stats.to_table(log),
        })
    else
        io.stderr:write("oracle: unknown mode " .. tostring(mode) .. "\n")
        os.exit(2)
    end
end