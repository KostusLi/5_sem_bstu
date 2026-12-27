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
/