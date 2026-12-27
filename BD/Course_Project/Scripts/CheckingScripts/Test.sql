
CREATE OR REPLACE FUNCTION FN_COMPARE_IM(p_test_id IN NUMBER, p_use_im IN NUMBER) RETURN NUMBER IS
    v_t0  TIMESTAMP;
    v_cnt NUMBER;
    v_sum NUMBER;
BEGIN
    v_t0 := SYSTIMESTAMP;

    FOR i IN 1..5 LOOP
        IF p_test_id = 1 THEN
            IF p_use_im = 0 THEN
                SELECT COUNT(*), SUM(c) INTO v_cnt, v_sum FROM (
                    SELECT /*+ NO_INMEMORY(a) */ status, COUNT(*) AS c, SUM(cabinet_number)
                    FROM APPOINTMENTS a
                    WHERE slot_start >= TIMESTAMP '2023-01-01 00:00:00'
                    GROUP BY status
                );
            ELSE
                SELECT COUNT(*), SUM(c) INTO v_cnt, v_sum FROM (
                    SELECT status, COUNT(*) AS c, SUM(cabinet_number)
                    FROM APPOINTMENTS a
                    WHERE slot_start >= TIMESTAMP '2023-01-01 00:00:00'
                    GROUP BY status
                );
            END IF;

        ELSIF p_test_id = 2 THEN
            IF p_use_im = 0 THEN
                SELECT COUNT(*), SUM(busy_slots) INTO v_cnt, v_sum FROM (
                    SELECT /*+ NO_INMEMORY(a) NO_INMEMORY(d) */
                           d.doctor_id, COUNT(a.appointment_id),
                           SUM(CASE WHEN a.status IN ('BOOKED', 'COMPLETED') THEN 1 ELSE 0 END) AS busy_slots
                    FROM DOCTORS d
                    JOIN APPOINTMENTS a ON d.doctor_id = a.doctor_id
                    GROUP BY d.doctor_id
                );
            ELSE
                SELECT COUNT(*), SUM(busy_slots) INTO v_cnt, v_sum FROM (
                    SELECT d.doctor_id, COUNT(a.appointment_id),
                           SUM(CASE WHEN a.status IN ('BOOKED', 'COMPLETED') THEN 1 ELSE 0 END) AS busy_slots
                    FROM DOCTORS d
                    JOIN APPOINTMENTS a ON d.doctor_id = a.doctor_id
                    GROUP BY d.doctor_id
                );
            END IF;

        ELSIF p_test_id = 3 THEN
            IF p_use_im = 0 THEN
                SELECT COUNT(*), SUM(total_net) INTO v_cnt, v_sum FROM (
                    SELECT /*+ NO_INMEMORY(p) */ status, COUNT(*), SUM(final_amount) AS total_net
                    FROM PAYMENTS p
                    GROUP BY status
                );
            ELSE
                SELECT COUNT(*), SUM(total_net) INTO v_cnt, v_sum FROM (
                    SELECT status, COUNT(*), SUM(final_amount) AS total_net
                    FROM PAYMENTS p
                    GROUP BY status
                );
            END IF;

        ELSIF p_test_id = 4 THEN
            IF p_use_im = 0 THEN
                SELECT COUNT(*), SUM(q) INTO v_cnt, v_sum FROM (
                    SELECT /*+ NO_INMEMORY(aps) NO_INMEMORY(a) */
                           aps.service_id, SUM(aps.quantity) AS q
                    FROM APPOINTMENT_SERVICES aps
                    JOIN APPOINTMENTS a ON aps.appointment_id = a.appointment_id
                    WHERE a.status = 'COMPLETED'
                    GROUP BY aps.service_id
                );
            ELSE
                SELECT COUNT(*), SUM(q) INTO v_cnt, v_sum FROM (
                    SELECT aps.service_id, SUM(aps.quantity) AS q
                    FROM APPOINTMENT_SERVICES aps
                    JOIN APPOINTMENTS a ON aps.appointment_id = a.appointment_id
                    WHERE a.status = 'COMPLETED'
                    GROUP BY aps.service_id
                );
            END IF;
        END IF;
    END LOOP;

    RETURN ROUND(
        (EXTRACT(SECOND FROM (SYSTIMESTAMP - v_t0)) +
         EXTRACT(MINUTE FROM (SYSTIMESTAMP - v_t0)) * 60) * 1000 / 5, 2
    );
END FN_COMPARE_IM;


SELECT 'APPOINTMENTS' AS table_name, COUNT(*) AS row_count FROM APPOINTMENTS
UNION ALL SELECT 'APPOINTMENT_SERVICES', COUNT(*) FROM APPOINTMENT_SERVICES
UNION ALL SELECT 'PAYMENTS', COUNT(*) FROM PAYMENTS
UNION ALL SELECT 'MEDICAL_RECORDS', COUNT(*) FROM MEDICAL_RECORDS
UNION ALL SELECT 'PATIENTS', COUNT(*) FROM PATIENTS
UNION ALL SELECT 'SERVICES', COUNT(*) FROM SERVICES
UNION ALL SELECT 'DOCTORS', COUNT(*) FROM DOCTORS;


SELECT name, ROUND(value / 1024 / 1024, 2) AS size_mb
FROM V$PARAMETER
WHERE name IN ('sga_max_size', 'inmemory_size', 'pga_aggregate_target');

SELECT segment_name,
       ROUND(bytes / 1024 / 1024, 2)              AS disk_mb,
       ROUND(inmemory_size / 1024 / 1024, 2)      AS inmemory_mb,
       ROUND(bytes / NULLIF(inmemory_size, 0), 2) AS ratio,
       populate_status,
       inmemory_compression
FROM V$IM_SEGMENTS
ORDER BY inmemory_size DESC;


WITH results AS (
    SELECT 1 AS id, '1. Статистика слотов расписания (374 400 строк)' AS query_name,
           FN_COMPARE_IM(1, 0) AS no_im_ms, FN_COMPARE_IM(1, 1) AS with_im_ms FROM DUAL
    UNION ALL
    SELECT 2, '2. Анализ загруженности врачей (374 400 строк)',
           FN_COMPARE_IM(2, 0), FN_COMPARE_IM(2, 1) FROM DUAL
    UNION ALL
    SELECT 3, '3. Сводка выручки по счетам (205 920 строк)',
           FN_COMPARE_IM(3, 0), FN_COMPARE_IM(3, 1) FROM DUAL
    UNION ALL
    SELECT 4, '4. Популярность оказанных услуг (JOIN 374k + 205k)',
           FN_COMPARE_IM(4, 0), FN_COMPARE_IM(4, 1) FROM DUAL
)
SELECT id,
       query_name                                 AS "Запрос",
       no_im_ms                                   AS "БЕЗ In-Memory (мс)",
       with_im_ms                                 AS "С In-Memory (мс)",
       ROUND(no_im_ms / NULLIF(with_im_ms, 0), 2) AS "Ускорение (раз)"
FROM results;


EXPLAIN PLAN FOR
SELECT /*+ FULL(a) NO_INMEMORY(a) */ appointment_id, doctor_id, slot_start, status
FROM APPOINTMENTS a WHERE patient_id = 125 AND status = 'BOOKED';
SELECT * FROM TABLE(DBMS_XPLAN.DISPLAY(FORMAT => 'BASIC +COST +BYTES'));

EXPLAIN PLAN FOR
SELECT /*+ INDEX(a IDX_APPOINTMENTS_PATIENT) */ appointment_id, doctor_id, slot_start, status
FROM APPOINTMENTS a WHERE patient_id = 125 AND status = 'BOOKED';
SELECT * FROM TABLE(DBMS_XPLAN.DISPLAY(FORMAT => 'BASIC +COST +BYTES'));


EXPLAIN PLAN FOR
SELECT /*+ NO_INMEMORY(a) */ status, COUNT(*), SUM(cabinet_number)
FROM APPOINTMENTS a WHERE slot_start >= TIMESTAMP '2023-01-01 00:00:00' GROUP BY status;
SELECT * FROM TABLE(DBMS_XPLAN.DISPLAY(FORMAT => 'BASIC +COST +BYTES'));

EXPLAIN PLAN FOR
SELECT status, COUNT(*), SUM(cabinet_number)
FROM APPOINTMENTS a WHERE slot_start >= TIMESTAMP '2023-01-01 00:00:00' GROUP BY status;
SELECT * FROM TABLE(DBMS_XPLAN.DISPLAY(FORMAT => 'BASIC +COST +BYTES'));


EXPLAIN PLAN FOR
SELECT /*+ NO_INMEMORY(pay) NO_INMEMORY(a) NO_INMEMORY(d) NO_INMEMORY(sp) */
       sp.specialty_name, TO_CHAR(a.slot_start, 'YYYY-MM') AS report_month,
       COUNT(pay.payment_id), SUM(pay.amount), SUM(pay.final_amount)
FROM PAYMENTS pay
JOIN APPOINTMENTS a ON pay.appointment_id = a.appointment_id
JOIN DOCTORS d      ON a.doctor_id = d.doctor_id
JOIN SPECIALTIES sp ON d.specialty_id = sp.specialty_id
WHERE pay.status = 'PAID'
  AND a.slot_start >= TIMESTAMP '2024-01-01 00:00:00'
  AND a.slot_start <  TIMESTAMP '2027-01-01 00:00:00'
GROUP BY sp.specialty_name, TO_CHAR(a.slot_start, 'YYYY-MM');
SELECT * FROM TABLE(DBMS_XPLAN.DISPLAY(FORMAT => 'BASIC +COST +BYTES'));

EXPLAIN PLAN FOR
SELECT /*+ VECTOR_TRANSFORM */
       sp.specialty_name, yr || '-' || LPAD(mn, 2, '0') AS report_month,
       cnt, gross_amt, net_rev
FROM (
    SELECT d.specialty_id,
           EXTRACT(YEAR FROM a.slot_start)  AS yr,
           EXTRACT(MONTH FROM a.slot_start) AS mn,
           COUNT(pay.payment_id)            AS cnt,
           SUM(pay.amount)                  AS gross_amt,
           SUM(pay.final_amount)            AS net_rev
    FROM PAYMENTS pay
    JOIN APPOINTMENTS a ON pay.appointment_id = a.appointment_id
    JOIN DOCTORS d      ON a.doctor_id = d.doctor_id
    WHERE pay.status = 'PAID'
      AND a.slot_start >= TIMESTAMP '2024-01-01 00:00:00'
      AND a.slot_start <  TIMESTAMP '2027-01-01 00:00:00'
    GROUP BY d.specialty_id, EXTRACT(YEAR FROM a.slot_start), EXTRACT(MONTH FROM a.slot_start)
) agg
JOIN SPECIALTIES sp ON agg.specialty_id = sp.specialty_id;
SELECT * FROM TABLE(DBMS_XPLAN.DISPLAY(FORMAT => 'BASIC +COST +BYTES'));


SELECT /*+ FULL(a) NO_RESULT_CACHE */ COUNT(*) FROM APPOINTMENTS a;
SELECT /*+ FULL(s) NO_RESULT_CACHE */ COUNT(*) FROM APPOINTMENT_SERVICES s;
SELECT /*+ FULL(p) NO_RESULT_CACHE */ COUNT(*) FROM PAYMENTS p;