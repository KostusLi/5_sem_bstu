GRANT CREATE JOB, CREATE PROCEDURE, CREATE TABLE TO HKV;

CREATE TABLE LAB14_SOURCE (
    ID           NUMBER(10) PRIMARY KEY,
    DATA_VAL     VARCHAR2(100),
    CREATED_DATE DATE DEFAULT SYSDATE,
    STATUS       VARCHAR2(20)
);

CREATE TABLE LAB14_ARCHIVE (
    ID            NUMBER(10) PRIMARY KEY,
    DATA_VAL      VARCHAR2(100),
    CREATED_DATE  DATE,
    ARCHIVED_DATE DATE DEFAULT SYSDATE
);

CREATE TABLE LAB14_LOG (
    LOG_ID      NUMBER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    PKG_NAME    VARCHAR2(30),
    START_TIME  DATE,
    END_TIME    DATE,
    STATUS      VARCHAR2(20),
    ROWS_MOVED  NUMBER,
    ERROR_MSG   VARCHAR2(4000)
);

CREATE TABLE LAB14_JOB_META (
    JOB_KEY VARCHAR2(30) PRIMARY KEY,
    JOB_ID  NUMBER
);

INSERT INTO LAB14_SOURCE (ID, DATA_VAL, CREATED_DATE, STATUS) VALUES (1, 'Запись 1 (на перенос)', SYSDATE - 10, 'READY');
INSERT INTO LAB14_SOURCE (ID, DATA_VAL, CREATED_DATE, STATUS) VALUES (2, 'Запись 2 (на перенос)', SYSDATE - 8,  'READY');
INSERT INTO LAB14_SOURCE (ID, DATA_VAL, CREATED_DATE, STATUS) VALUES (3, 'Запись 3 (оставить)',   SYSDATE - 1,  'ACTIVE');
COMMIT;

CREATE OR REPLACE PACKAGE PKG_LAB14_JOB AS
    PROCEDURE WORKER_PROC;

    PROCEDURE START_WEEKLY_JOB(
        p_first_run IN DATE DEFAULT SYSDATE,
        p_interval  IN VARCHAR2 DEFAULT 'SYSDATE + 7'
    );

    PROCEDURE RUN_NOW;
    FUNCTION IS_RUNNING RETURN VARCHAR2;
    FUNCTION CHECK_EXECUTION_STATUS RETURN VARCHAR2;
    PROCEDURE RESCHEDULE(p_new_time IN DATE);
    PROCEDURE SET_PAUSED(p_pause IN BOOLEAN);
    PROCEDURE CANCEL_JOB;
END PKG_LAB14_JOB;
/

CREATE OR REPLACE PACKAGE BODY PKG_LAB14_JOB AS

    PROCEDURE WRITE_LOG(
        p_start IN DATE,
        p_end   IN DATE,
        p_stat  IN VARCHAR2,
        p_rows  IN NUMBER,
        p_err   IN VARCHAR2 DEFAULT NULL
    ) IS
        PRAGMA AUTONOMOUS_TRANSACTION;
    BEGIN
        INSERT INTO LAB14_LOG (PKG_NAME, START_TIME, END_TIME, STATUS, ROWS_MOVED, ERROR_MSG)
        VALUES ('PKG_LAB14_JOB', p_start, p_end, p_stat, p_rows, p_err);
        COMMIT;
    END WRITE_LOG;

    FUNCTION GET_SAVED_JOB_ID RETURN NUMBER IS
        v_id NUMBER;
    BEGIN
        SELECT JOB_ID INTO v_id FROM LAB14_JOB_META WHERE JOB_KEY = 'WEEKLY_MOVE';
        RETURN v_id;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN RETURN NULL;
    END GET_SAVED_JOB_ID;

    PROCEDURE WORKER_PROC IS
        v_start DATE := SYSDATE;
        v_cnt   NUMBER := 0;
        v_err   VARCHAR2(4000);
    BEGIN
        INSERT INTO LAB14_ARCHIVE (ID, DATA_VAL, CREATED_DATE, ARCHIVED_DATE)
        SELECT ID, DATA_VAL, CREATED_DATE, SYSDATE
        FROM LAB14_SOURCE
        WHERE STATUS = 'READY';

        v_cnt := SQL%ROWCOUNT;

        DELETE FROM LAB14_SOURCE
        WHERE STATUS = 'READY';

        COMMIT;
        WRITE_LOG(v_start, SYSDATE, 'SUCCESS', v_cnt, NULL);
    EXCEPTION
        WHEN OTHERS THEN
            v_err := SQLERRM;
            ROLLBACK;
            WRITE_LOG(v_start, SYSDATE, 'FAILED', 0, v_err);
            RAISE;
    END WORKER_PROC;

    PROCEDURE START_WEEKLY_JOB(
        p_first_run IN DATE DEFAULT SYSDATE,
        p_interval  IN VARCHAR2 DEFAULT 'SYSDATE + 7'
    ) IS
        v_job_id NUMBER;
    BEGIN
        DBMS_JOB.SUBMIT(
            job       => v_job_id,
            what      => 'PKG_LAB14_JOB.WORKER_PROC;',
            next_date => p_first_run,
            interval  => p_interval
        );

        MERGE INTO LAB14_JOB_META m
        USING (SELECT 'WEEKLY_MOVE' AS k, v_job_id AS id FROM DUAL) s
        ON (m.JOB_KEY = s.k)
        WHEN MATCHED THEN UPDATE SET m.JOB_ID = s.id
        WHEN NOT MATCHED THEN INSERT (JOB_KEY, JOB_ID) VALUES (s.k, s.id);

        COMMIT;
        DBMS_OUTPUT.PUT_LINE('DBMS_JOB создан. JOB_ID = ' || v_job_id);
    END START_WEEKLY_JOB;

    PROCEDURE RUN_NOW IS
        v_job_id NUMBER := GET_SAVED_JOB_ID;
    BEGIN
        DBMS_JOB.RUN(v_job_id);
        DBMS_OUTPUT.PUT_LINE('Задание ' || v_job_id || ' выполнено принудительно.');
    END RUN_NOW;

    FUNCTION IS_RUNNING RETURN VARCHAR2 IS
        v_job_id    NUMBER := GET_SAVED_JOB_ID;
        v_this_date DATE;
    BEGIN
        IF v_job_id IS NULL THEN
            RETURN 'Задание не зарегистрировано';
        END IF;

        SELECT THIS_DATE INTO v_this_date FROM USER_JOBS WHERE JOB = v_job_id;

        IF v_this_date IS NOT NULL THEN
            RETURN 'ВЫПОЛНЯЕТСЯ СЕЙЧАС (старт: ' || TO_CHAR(v_this_date, 'DD.MM.YYYY HH24:MI:SS') || ')';
        ELSE
            RETURN 'Не выполняется (ожидает следующего запуска)';
        END IF;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            RETURN 'Задание отсутствует в очереди USER_JOBS';
    END IS_RUNNING;

    FUNCTION CHECK_EXECUTION_STATUS RETURN VARCHAR2 IS
        v_job_id    NUMBER := GET_SAVED_JOB_ID;
        v_last_date DATE;
        v_failures  NUMBER;
        v_broken    VARCHAR2(1);
    BEGIN
        SELECT LAST_DATE, FAILURES, BROKEN
        INTO v_last_date, v_failures, v_broken
        FROM USER_JOBS
        WHERE JOB = v_job_id;

        IF v_last_date IS NULL THEN
            RETURN 'Задание ещё ни разу не запускалось. Broken=' || v_broken;
        ELSE
            RETURN 'Последний запуск: ' || TO_CHAR(v_last_date, 'DD.MM.YYYY HH24:MI:SS') ||
                   ' | Ошибок подряд: ' || NVL(v_failures, 0) || ' | Broken=' || v_broken;
        END IF;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            RETURN 'Задание не найдено в USER_JOBS';
    END CHECK_EXECUTION_STATUS;

    PROCEDURE RESCHEDULE(p_new_time IN DATE) IS
        v_job_id NUMBER := GET_SAVED_JOB_ID;
    BEGIN
        DBMS_JOB.NEXT_DATE(v_job_id, p_new_time);
        COMMIT;
        DBMS_OUTPUT.PUT_LINE('Новое время запуска: ' || TO_CHAR(p_new_time, 'DD.MM.YYYY HH24:MI:SS'));
    END RESCHEDULE;

    PROCEDURE SET_PAUSED(p_pause IN BOOLEAN) IS
        v_job_id NUMBER := GET_SAVED_JOB_ID;
    BEGIN
        IF p_pause THEN
            DBMS_JOB.BROKEN(v_job_id, TRUE);
            DBMS_OUTPUT.PUT_LINE('Задание ' || v_job_id || ' приостановлено (BROKEN = Y).');
        ELSE
            DBMS_JOB.BROKEN(v_job_id, FALSE, SYSDATE + 7);
            DBMS_OUTPUT.PUT_LINE('Задание ' || v_job_id || ' возобновлено.');
        END IF;
        COMMIT;
    END SET_PAUSED;

    PROCEDURE CANCEL_JOB IS
        v_job_id NUMBER := GET_SAVED_JOB_ID;
    BEGIN
        DBMS_JOB.REMOVE(v_job_id);
        DELETE FROM LAB14_JOB_META WHERE JOB_KEY = 'WEEKLY_MOVE';
        COMMIT;
        DBMS_OUTPUT.PUT_LINE('Задание ' || v_job_id || ' удалено.');
    END CANCEL_JOB;

END PKG_LAB14_JOB;
/

BEGIN
    PKG_LAB14_JOB.START_WEEKLY_JOB(SYSDATE + 1/24, 'SYSDATE + 7');
    DBMS_OUTPUT.PUT_LINE(PKG_LAB14_JOB.IS_RUNNING);

    PKG_LAB14_JOB.RUN_NOW;
    DBMS_OUTPUT.PUT_LINE(PKG_LAB14_JOB.CHECK_EXECUTION_STATUS);
END;
/

INSERT INTO LAB14_SOURCE VALUES (1, 'Дубликат ID=1', SYSDATE, 'READY');
COMMIT;

BEGIN
    PKG_LAB14_JOB.WORKER_PROC;
EXCEPTION
    WHEN OTHERS THEN
        DBMS_OUTPUT.PUT_LINE('Поймана ожидаемая ошибка при тесте: ' || SQLERRM);
END;
/

DELETE FROM LAB14_SOURCE WHERE ID = 1;
COMMIT;

BEGIN
    PKG_LAB14_JOB.RESCHEDULE(TRUNC(SYSDATE + 7) + 3/24);
    PKG_LAB14_JOB.SET_PAUSED(TRUE);
    PKG_LAB14_JOB.SET_PAUSED(FALSE);
    PKG_LAB14_JOB.CANCEL_JOB;
END;
/

SELECT * FROM LAB14_SOURCE;
SELECT * FROM LAB14_ARCHIVE;
SELECT * FROM LAB14_LOG;

CREATE OR REPLACE PACKAGE PKG_LAB14_SCHEDULER AS
    c_job_name CONSTANT VARCHAR2(30) := 'JOB_LAB14_WEEKLY_ARCHIVE';

    PROCEDURE WORKER_PROC;

    PROCEDURE START_WEEKLY_JOB(
        p_start_date      IN TIMESTAMP WITH TIME ZONE DEFAULT SYSTIMESTAMP,
        p_repeat_interval IN VARCHAR2 DEFAULT 'FREQ=WEEKLY; BYDAY=MON; BYHOUR=3; BYMINUTE=0; BYSECOND=0'
    );

    PROCEDURE RUN_NOW;
    FUNCTION IS_RUNNING RETURN VARCHAR2;
    FUNCTION CHECK_EXECUTION_STATUS RETURN VARCHAR2;
    PROCEDURE RESCHEDULE(p_new_time IN TIMESTAMP WITH TIME ZONE);
    PROCEDURE PAUSE_JOB;
    PROCEDURE RESUME_JOB;
    PROCEDURE CANCEL_JOB;
END PKG_LAB14_SCHEDULER;
/

CREATE OR REPLACE PACKAGE BODY PKG_LAB14_SCHEDULER AS

    PROCEDURE WRITE_LOG(
        p_start IN DATE,
        p_end   IN DATE,
        p_stat  IN VARCHAR2,
        p_rows  IN NUMBER,
        p_err   IN VARCHAR2 DEFAULT NULL
    ) IS
        PRAGMA AUTONOMOUS_TRANSACTION;
    BEGIN
        INSERT INTO LAB14_LOG (PKG_NAME, START_TIME, END_TIME, STATUS, ROWS_MOVED, ERROR_MSG)
        VALUES ('PKG_LAB14_SCHEDULER', p_start, p_end, p_stat, p_rows, p_err);
        COMMIT;
    END WRITE_LOG;

    PROCEDURE WORKER_PROC IS
        v_start DATE := SYSDATE;
        v_cnt   NUMBER := 0;
        v_err   VARCHAR2(4000);
    BEGIN
        INSERT INTO LAB14_ARCHIVE (ID, DATA_VAL, CREATED_DATE, ARCHIVED_DATE)
        SELECT ID, DATA_VAL, CREATED_DATE, SYSDATE
        FROM LAB14_SOURCE
        WHERE STATUS = 'READY';

        v_cnt := SQL%ROWCOUNT;

        DELETE FROM LAB14_SOURCE
        WHERE STATUS = 'READY';

        COMMIT;
        WRITE_LOG(v_start, SYSDATE, 'SUCCESS', v_cnt, NULL);
    EXCEPTION
        WHEN OTHERS THEN
            v_err := SQLERRM;
            ROLLBACK;
            WRITE_LOG(v_start, SYSDATE, 'FAILED', 0, v_err);
            RAISE;
    END WORKER_PROC;

    PROCEDURE START_WEEKLY_JOB(
        p_start_date      IN TIMESTAMP WITH TIME ZONE DEFAULT SYSTIMESTAMP,
        p_repeat_interval IN VARCHAR2 DEFAULT 'FREQ=WEEKLY; BYDAY=MON; BYHOUR=3; BYMINUTE=0; BYSECOND=0'
    ) IS
    BEGIN
        DBMS_SCHEDULER.CREATE_JOB(
            job_name        => c_job_name,
            job_type        => 'STORED_PROCEDURE',
            job_action      => 'PKG_LAB14_SCHEDULER.WORKER_PROC',
            start_date      => p_start_date,
            repeat_interval => p_repeat_interval,
            enabled         => TRUE,
            comments        => 'Еженедельное архивирование данных (Лаб 14)'
        );
        DBMS_OUTPUT.PUT_LINE('DBMS_SCHEDULER задание ' || c_job_name || ' создано.');
    END START_WEEKLY_JOB;

    PROCEDURE RUN_NOW IS
    BEGIN
        DBMS_SCHEDULER.RUN_JOB(job_name => c_job_name, use_current_session => TRUE);
        DBMS_OUTPUT.PUT_LINE('Задание ' || c_job_name || ' выполнено.');
    END RUN_NOW;

    FUNCTION IS_RUNNING RETURN VARCHAR2 IS
        v_state VARCHAR2(20);
    BEGIN
        SELECT STATE INTO v_state
        FROM USER_SCHEDULER_JOBS
        WHERE JOB_NAME = c_job_name;

        IF v_state = 'RUNNING' THEN
            RETURN 'ВЫПОЛНЯЕТСЯ СЕЙЧАС (STATE = RUNNING)';
        ELSE
            RETURN 'Не выполняется (текущее состояние: ' || v_state || ')';
        END IF;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            RETURN 'Задание не найдено в USER_SCHEDULER_JOBS';
    END IS_RUNNING;

    FUNCTION CHECK_EXECUTION_STATUS RETURN VARCHAR2 IS
        v_last_start TIMESTAMP WITH TIME ZONE;
        v_run_count  NUMBER;
        v_fail_count NUMBER;
        v_state      VARCHAR2(20);
    BEGIN
        SELECT LAST_START_DATE, RUN_COUNT, FAILURE_COUNT, STATE
        INTO v_last_start, v_run_count, v_fail_count, v_state
        FROM USER_SCHEDULER_JOBS
        WHERE JOB_NAME = c_job_name;

        RETURN 'Состояние: ' || v_state ||
               ' | Запусков: ' || v_run_count ||
               ' | Ошибок: ' || v_fail_count ||
               ' | Последний старт: ' || NVL(TO_CHAR(v_last_start, 'DD.MM.YYYY HH24:MI:SS'), 'не было');
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            RETURN 'Задание не найдено';
    END CHECK_EXECUTION_STATUS;

    PROCEDURE RESCHEDULE(p_new_time IN TIMESTAMP WITH TIME ZONE) IS
    BEGIN
        DBMS_SCHEDULER.SET_ATTRIBUTE(
            name      => c_job_name,
            attribute => 'START_DATE',
            value     => p_new_time
        );
        DBMS_OUTPUT.PUT_LINE('Время старта обновлено.');
    END RESCHEDULE;

    PROCEDURE PAUSE_JOB IS
    BEGIN
        DBMS_SCHEDULER.DISABLE(name => c_job_name, force => TRUE);
        DBMS_OUTPUT.PUT_LINE('Задание приостановлено (DISABLED).');
    END PAUSE_JOB;

    PROCEDURE RESUME_JOB IS
    BEGIN
        DBMS_SCHEDULER.ENABLE(name => c_job_name);
        DBMS_OUTPUT.PUT_LINE('Задание возобновлено (ENABLED).');
    END RESUME_JOB;

    PROCEDURE CANCEL_JOB IS
    BEGIN
        DBMS_SCHEDULER.DROP_JOB(job_name => c_job_name, force => TRUE);
        DBMS_OUTPUT.PUT_LINE('Задание удалено.');
    END CANCEL_JOB;

END PKG_LAB14_SCHEDULER;
/

INSERT INTO LAB14_SOURCE VALUES (4, 'Запись 4 (для Scheduler)', SYSDATE - 5, 'READY');
COMMIT;

BEGIN
    PKG_LAB14_SCHEDULER.START_WEEKLY_JOB(SYSTIMESTAMP + INTERVAL '1' HOUR);
    DBMS_OUTPUT.PUT_LINE(PKG_LAB14_SCHEDULER.IS_RUNNING);

    PKG_LAB14_SCHEDULER.RUN_NOW;
    DBMS_OUTPUT.PUT_LINE(PKG_LAB14_SCHEDULER.CHECK_EXECUTION_STATUS);

    PKG_LAB14_SCHEDULER.RESCHEDULE(SYSTIMESTAMP + INTERVAL '7' DAY);
    PKG_LAB14_SCHEDULER.PAUSE_JOB;
    PKG_LAB14_SCHEDULER.RESUME_JOB;
    PKG_LAB14_SCHEDULER.CANCEL_JOB;
END;
/

SELECT * FROM LAB14_SOURCE;
SELECT * FROM LAB14_ARCHIVE;
SELECT * FROM LAB14_LOG ORDER BY LOG_ID;