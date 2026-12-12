-- One row per run. Seats are codes chosen by the teacher (for example "07"), never names.
CREATE TABLE IF NOT EXISTS run (
    id           INTEGER PRIMARY KEY,
    at           TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    class        TEXT NOT NULL,
    seat         TEXT NOT NULL,
    program      TEXT NOT NULL,
    program_hash TEXT NOT NULL,
    level        TEXT NOT NULL,             -- which simulator features were on
    settings     TEXT NOT NULL DEFAULT '',  -- parameters changed from their defaults
    seed         INTEGER NOT NULL,
    verdict      TEXT NOT NULL CHECK (verdict IN ('pass', 'fail', 'error')),
    reason       TEXT NOT NULL DEFAULT '',  -- first finding, '' when passed
    points_held  INTEGER NOT NULL,
    seconds      REAL NOT NULL,
    hardest_bump REAL NOT NULL,
    state_hash   TEXT NOT NULL,
    replays      INTEGER NOT NULL           -- 1 if re-simulating the commands gave the same hash
);
CREATE INDEX IF NOT EXISTS run_by_seat ON run (class, seat, seed);

CREATE TABLE IF NOT EXISTS finding (
    run_id INTEGER NOT NULL REFERENCES run (id) ON DELETE CASCADE,
    rank   INTEGER NOT NULL,                -- 1 = most likely cause
    code   TEXT NOT NULL,
    line   INTEGER,                         -- in the student's file, when known
    detail TEXT NOT NULL DEFAULT '',
    value  REAL,
    PRIMARY KEY (run_id, rank)
) WITHOUT ROWID;

-- The message catalogue, so that plain SQL tools can show titles.
CREATE TABLE IF NOT EXISTS mistake (
    code TEXT PRIMARY KEY, kind TEXT NOT NULL, title TEXT NOT NULL, hint TEXT NOT NULL
) WITHOUT ROWID;

-- Which mistakes are common, counted by seat so one student retrying 30 times counts once.
CREATE VIEW IF NOT EXISTS common_mistakes AS
SELECT r.class, f.code, m.kind, m.title,
       COUNT(DISTINCT r.seat) AS seats,
       COUNT(*)               AS runs,
       ROUND(100.0 * COUNT(DISTINCT r.seat)
             / (SELECT COUNT(DISTINCT seat) FROM run WHERE class = r.class)) AS percent_of_class
FROM finding f JOIN run r ON r.id = f.run_id JOIN mistake m ON m.code = f.code
WHERE m.kind <> 'note' AND f.rank = 1
GROUP BY r.class, f.code;

-- For each mistake: how many of those seats later passed, and after how many more runs.
CREATE VIEW IF NOT EXISTS recovery AS
WITH first_seen AS (
    SELECT r.class, r.seat, f.code, MIN(r.id) AS run_id
    FROM finding f JOIN run r ON r.id = f.run_id WHERE f.rank = 1 GROUP BY r.class, r.seat, f.code
), then_passed AS (
    SELECT s.*, (SELECT MIN(p.id) FROM run p WHERE p.class = s.class AND p.seat = s.seat
                 AND p.id > s.run_id AND p.verdict = 'pass') AS pass_id
    FROM first_seen s
)
SELECT t.class, t.code, COUNT(*) AS seats, COUNT(t.pass_id) AS later_passed,
       -- Seats that never passed give NULL, which AVG leaves out.
       AVG(CASE WHEN t.pass_id IS NOT NULL THEN
           (SELECT COUNT(*) FROM run r WHERE r.class = t.class AND r.seat = t.seat
            AND r.id > t.run_id AND r.id <= t.pass_id) END) AS mean_runs_to_pass
FROM then_passed t GROUP BY t.class, t.code;

-- Seats whose last three runs all failed for the same reason: who to visit first.
CREATE VIEW IF NOT EXISTS stuck AS
WITH recent AS (
    SELECT *, ROW_NUMBER() OVER (PARTITION BY class, seat ORDER BY id DESC) AS back FROM run
)
SELECT class, seat, MIN(reason) AS code
FROM recent WHERE back <= 3
GROUP BY class, seat
HAVING COUNT(*) = 3 AND MIN(reason) = MAX(reason) AND MIN(reason) <> '';
