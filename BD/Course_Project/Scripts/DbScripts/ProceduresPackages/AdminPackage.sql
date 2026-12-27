CREATE OR REPLACE PACKAGE PKG_ADMIN AS
    PROCEDURE extend_schedule(p_doctor_id IN NUMBER DEFAULT NULL);

    PROCEDURE add_staff_user(
        p_role_name    IN  VARCHAR2,
        p_login        IN  VARCHAR2,
        p_password     IN  VARCHAR2,
        p_full_name    IN  VARCHAR2,
        p_phone        IN  VARCHAR2,
        p_specialty_id IN  NUMBER DEFAULT NULL,
        p_new_user_id  OUT NUMBER
    );

    PROCEDURE update_staff_user(
        p_user_id      IN NUMBER,
        p_full_name    IN VARCHAR2,
        p_phone        IN VARCHAR2,
        p_specialty_id IN NUMBER DEFAULT NULL,
        p_is_active    IN NUMBER DEFAULT 1
    );

    PROCEDURE deactivate_staff_user(p_user_id IN NUMBER);

    PROCEDURE get_staff_list(p_cursor OUT SYS_REFCURSOR);
    PROCEDURE get_specialties(p_cursor OUT SYS_REFCURSOR);

    PROCEDURE add_service(
        p_specialty_id IN  NUMBER,
        p_service_name IN  VARCHAR2,
        p_price        IN  NUMBER,
        p_service_id   OUT NUMBER
    );

    PROCEDURE update_service(
        p_service_id   IN NUMBER,
        p_service_name IN VARCHAR2,
        p_price        IN NUMBER
    );

    PROCEDURE delete_service(p_service_id IN NUMBER);

    PROCEDURE report_financial_by_specialty(
        p_date_from IN  DATE,
        p_date_to   IN  DATE,
        p_cursor    OUT SYS_REFCURSOR
    );

    PROCEDURE report_doctor_workload(
        p_date_from IN  DATE,
        p_date_to   IN  DATE,
        p_cursor    OUT SYS_REFCURSOR
    );

    PROCEDURE report_service_trends(
        p_year_prev IN  NUMBER,
        p_year_curr IN  NUMBER,
        p_cursor    OUT SYS_REFCURSOR
    );
END PKG_ADMIN;
/

CREATE OR REPLACE PACKAGE BODY PKG_ADMIN AS

    PROCEDURE extend_schedule(p_doctor_id IN NUMBER DEFAULT NULL) IS
        v_now TIMESTAMP := CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP);
        v_today DATE := TRUNC(v_now);
        v_until DATE := ADD_MONTHS(TRUNC(v_today, 'MM'), 2);
        v_room APPOINTMENTS.cabinet_number%TYPE;
        v_role ROLES.role_id%TYPE;
    BEGIN
        FOR doc IN (
            SELECT d.doctor_id
            FROM DOCTORS d JOIN USERS u ON u.user_id = d.user_id
            WHERE u.is_active = 1
              AND (p_doctor_id IS NULL OR d.doctor_id = p_doctor_id)
            ORDER BY d.doctor_id
            FOR UPDATE OF d.doctor_id
        ) LOOP
            SELECT MAX(cabinet_number) KEEP (DENSE_RANK LAST ORDER BY slot_start)
            INTO v_room FROM APPOINTMENTS WHERE doctor_id = doc.doctor_id;

            IF v_room IS NULL THEN
                SELECT role_id INTO v_role FROM ROLES WHERE role_name = 'DOCTOR' FOR UPDATE;
                SELECT MIN(room_no) INTO v_room
                FROM (SELECT 200 + LEVEL AS room_no FROM dual CONNECT BY LEVEL <= 799)
                WHERE room_no NOT IN (
                    SELECT cabinet_number FROM APPOINTMENTS WHERE cabinet_number >= 201
                );
                IF v_room IS NULL THEN
                    RAISE_APPLICATION_ERROR(-20064, 'Нет свободных кабинетов в диапазоне 201-999.');
                END IF;
            END IF;

            INSERT INTO APPOINTMENTS (doctor_id, slot_start, cabinet_number, status)
            WITH days_grid AS (
                SELECT v_today + LEVEL - 1 AS work_day
                FROM dual CONNECT BY LEVEL <= v_until - v_today
            ), times_grid AS (
                SELECT NUMTODSINTERVAL(540 + (LEVEL - 1) * 30, 'MINUTE') AS offset_time
                FROM dual CONNECT BY LEVEL <= 18
            ), slots AS (
                SELECT CAST(work_day AS TIMESTAMP) + offset_time AS starts_at
                FROM days_grid CROSS JOIN times_grid
                WHERE work_day - TRUNC(work_day, 'IW') < 5
            )
            SELECT doc.doctor_id, s.starts_at, v_room, 'AVAILABLE'
            FROM slots s
            WHERE s.starts_at > v_now
              AND NOT EXISTS (
                  SELECT 1 FROM APPOINTMENTS a
                  WHERE a.doctor_id = doc.doctor_id AND a.slot_start = s.starts_at
              );
        END LOOP;
    END extend_schedule;

    PROCEDURE add_staff_user(
        p_role_name    IN  VARCHAR2,
        p_login        IN  VARCHAR2,
        p_password     IN  VARCHAR2,
        p_full_name    IN  VARCHAR2,
        p_phone        IN  VARCHAR2,
        p_specialty_id IN  NUMBER DEFAULT NULL,
        p_new_user_id  OUT NUMBER
    ) IS
        v_role_id ROLES.role_id%TYPE;
        v_doc_id  DOCTORS.doctor_id%TYPE;
    BEGIN
        SELECT role_id INTO v_role_id
        FROM ROLES
        WHERE role_name = UPPER(TRIM(p_role_name));

        IF UPPER(TRIM(p_role_name)) = 'DOCTOR' AND p_specialty_id IS NULL THEN
            RAISE_APPLICATION_ERROR(-20020, 'Для роли DOCTOR необходимо указать специальность.');
        END IF;

        INSERT INTO USERS (role_id, login, password_hash, full_name, phone, is_active)
        VALUES (v_role_id, TRIM(p_login), PKG_COMMON.fn_hash_password(p_password), TRIM(p_full_name), p_phone, 1)
        RETURNING user_id INTO p_new_user_id;

        IF UPPER(TRIM(p_role_name)) = 'DOCTOR' THEN
            INSERT INTO DOCTORS (user_id, specialty_id)
            VALUES (p_new_user_id, p_specialty_id)
            RETURNING doctor_id INTO v_doc_id;

            extend_schedule(v_doc_id);
        END IF;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            RAISE_APPLICATION_ERROR(-20021, 'Указанная роль не существует.');
        WHEN DUP_VAL_ON_INDEX THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20022, 'Пользователь с таким логином уже существует.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END add_staff_user;

    PROCEDURE update_staff_user(
        p_user_id      IN NUMBER,
        p_full_name    IN VARCHAR2,
        p_phone        IN VARCHAR2,
        p_specialty_id IN NUMBER DEFAULT NULL,
        p_is_active    IN NUMBER DEFAULT 1
    ) IS
    BEGIN
        UPDATE USERS
        SET full_name = TRIM(p_full_name),
            phone     = p_phone,
            is_active = p_is_active
        WHERE user_id = p_user_id;

        IF SQL%ROWCOUNT = 0 THEN
            RAISE_APPLICATION_ERROR(-20023, 'Пользователь не найден.');
        END IF;

        IF p_specialty_id IS NOT NULL THEN
            UPDATE DOCTORS
            SET specialty_id = p_specialty_id
            WHERE user_id = p_user_id;
        END IF;

        IF p_is_active = 1 THEN
            FOR doc IN (SELECT doctor_id FROM DOCTORS WHERE user_id = p_user_id) LOOP
                extend_schedule(doc.doctor_id);
            END LOOP;
        END IF;
        COMMIT;
    EXCEPTION
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END update_staff_user;

    PROCEDURE deactivate_staff_user(p_user_id IN NUMBER) IS
    BEGIN
        UPDATE USERS
        SET is_active = 0
        WHERE user_id = p_user_id;

        IF SQL%ROWCOUNT = 0 THEN
            RAISE_APPLICATION_ERROR(-20023, 'Пользователь не найден.');
        END IF;
        COMMIT;
    END deactivate_staff_user;

    PROCEDURE get_staff_list(p_cursor OUT SYS_REFCURSOR) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT u.user_id, r.role_name, u.login, u.full_name, u.phone, u.is_active,
                   d.doctor_id, s.specialty_id, s.specialty_name
            FROM USERS u
            JOIN ROLES r ON u.role_id = r.role_id
            LEFT JOIN DOCTORS d ON u.user_id = d.user_id
            LEFT JOIN SPECIALTIES s ON d.specialty_id = s.specialty_id
            ORDER BY u.user_id;
    END get_staff_list;

    PROCEDURE get_specialties(p_cursor OUT SYS_REFCURSOR) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT specialty_id, specialty_name
            FROM SPECIALTIES
            ORDER BY specialty_name;
    END get_specialties;

    PROCEDURE add_service(
        p_specialty_id IN  NUMBER,
        p_service_name IN  VARCHAR2,
        p_price        IN  NUMBER,
        p_service_id   OUT NUMBER
    ) IS
    BEGIN
        INSERT INTO SERVICES (specialty_id, service_name, price)
        VALUES (p_specialty_id, TRIM(p_service_name), p_price)
        RETURNING service_id INTO p_service_id;
        COMMIT;
    EXCEPTION
        WHEN DUP_VAL_ON_INDEX THEN
            RAISE_APPLICATION_ERROR(-20024, 'Услуга с таким названием уже существует в данной специальности.');
    END add_service;

    PROCEDURE update_service(
        p_service_id   IN NUMBER,
        p_service_name IN VARCHAR2,
        p_price        IN NUMBER
    ) IS
    BEGIN
        UPDATE SERVICES
        SET service_name = TRIM(p_service_name),
            price        = p_price
        WHERE service_id = p_service_id;

        IF SQL%ROWCOUNT = 0 THEN
            RAISE_APPLICATION_ERROR(-20025, 'Услуга не найдена.');
        END IF;
        COMMIT;
    END update_service;

    PROCEDURE delete_service(p_service_id IN NUMBER) IS
        v_used_count NUMBER;
    BEGIN
        SELECT COUNT(*) INTO v_used_count
        FROM APPOINTMENT_SERVICES
        WHERE service_id = p_service_id;

        IF v_used_count > 0 THEN
            RAISE_APPLICATION_ERROR(-20026, 'Невозможно удалить услугу, так как она уже зафиксирована в проведённых приёмах.');
        END IF;

        DELETE FROM SERVICES WHERE service_id = p_service_id;
        COMMIT;
    END delete_service;

    PROCEDURE report_financial_by_specialty(
        p_date_from IN  DATE,
        p_date_to   IN  DATE,
        p_cursor    OUT SYS_REFCURSOR
    ) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT /*+ VECTOR_TRANSFORM */
                sp.specialty_name,
                agg.yr || '-' || LPAD(agg.mn, 2, '0') AS report_month,
                agg.paid_invoices_count,
                agg.gross_amount,
                agg.net_revenue,
                agg.avg_check
            FROM (
                SELECT 
                    d.specialty_id,
                    EXTRACT(YEAR FROM a.slot_start)  AS yr,
                    EXTRACT(MONTH FROM a.slot_start) AS mn,
                    COUNT(pay.payment_id)            AS paid_invoices_count,
                    SUM(pay.amount)                  AS gross_amount,
                    SUM(pay.final_amount)            AS net_revenue,
                    ROUND(AVG(pay.final_amount), 2)  AS avg_check
                FROM PAYMENTS pay
                JOIN APPOINTMENTS a ON pay.appointment_id = a.appointment_id
                JOIN DOCTORS d      ON a.doctor_id = d.doctor_id
                WHERE pay.status = 'PAID'
                  AND a.slot_start >= CAST(TRUNC(p_date_from) AS TIMESTAMP)
                  AND a.slot_start <  CAST(TRUNC(p_date_to) + 1 AS TIMESTAMP)
                GROUP BY d.specialty_id, EXTRACT(YEAR FROM a.slot_start), EXTRACT(MONTH FROM a.slot_start)
            ) agg
            JOIN SPECIALTIES sp ON agg.specialty_id = sp.specialty_id
            ORDER BY report_month DESC, net_revenue DESC;
    END report_financial_by_specialty;

    PROCEDURE report_doctor_workload(
        p_date_from IN  DATE,
        p_date_to   IN  DATE,
        p_cursor    OUT SYS_REFCURSOR
    ) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT 
                d.doctor_id,
                u.full_name AS doctor_name,
                sp.specialty_name,
                COUNT(a.appointment_id) AS total_slots,
                SUM(CASE WHEN a.status IN ('BOOKED', 'COMPLETED', 'NO_SHOW') THEN 1 ELSE 0 END) AS busy_slots,
                SUM(CASE WHEN a.status = 'COMPLETED' THEN 1 ELSE 0 END)              AS completed_slots,
                SUM(CASE WHEN a.status = 'AVAILABLE' THEN 1 ELSE 0 END)              AS free_slots,
                ROUND(
                    SUM(CASE WHEN a.status IN ('BOOKED', 'COMPLETED', 'NO_SHOW') THEN 1 ELSE 0 END) * 100.0 /
                    NULLIF(COUNT(a.appointment_id), 0), 2
                ) AS workload_percent
            FROM DOCTORS d
            JOIN USERS u        ON d.user_id = u.user_id
            JOIN SPECIALTIES sp ON d.specialty_id = sp.specialty_id
            JOIN APPOINTMENTS a ON d.doctor_id = a.doctor_id
            WHERE a.slot_start >= CAST(TRUNC(p_date_from) AS TIMESTAMP)
              AND a.slot_start <  CAST(TRUNC(p_date_to) + 1 AS TIMESTAMP)
            GROUP BY d.doctor_id, u.full_name, sp.specialty_name
            ORDER BY workload_percent DESC;
    END report_doctor_workload;

    PROCEDURE report_service_trends(
        p_year_prev IN  NUMBER,
        p_year_curr IN  NUMBER,
        p_cursor    OUT SYS_REFCURSOR
    ) IS
    BEGIN
        OPEN p_cursor FOR
            WITH yearly_stats AS (
                SELECT 
                    s.service_id,
                    s.service_name,
                    sp.specialty_name,
                    SUM(CASE WHEN EXTRACT(YEAR FROM a.slot_start) = p_year_prev THEN aps.quantity ELSE 0 END) AS qty_prev_year,
                    SUM(CASE WHEN EXTRACT(YEAR FROM a.slot_start) = p_year_curr THEN aps.quantity ELSE 0 END) AS qty_curr_year,
                    SUM(CASE WHEN EXTRACT(YEAR FROM a.slot_start) = p_year_curr THEN aps.quantity * aps.current_price ELSE 0 END) AS revenue_curr_year
                FROM SERVICES s
                JOIN SPECIALTIES sp                ON s.specialty_id = sp.specialty_id
                LEFT JOIN APPOINTMENT_SERVICES aps ON s.service_id = aps.service_id
                LEFT JOIN APPOINTMENTS a           ON aps.appointment_id = a.appointment_id
                                                  AND a.status = 'COMPLETED'
                                                  AND EXTRACT(YEAR FROM a.slot_start) IN (p_year_prev, p_year_curr)
                GROUP BY s.service_id, s.service_name, sp.specialty_name
            )
            SELECT 
                service_id,
                specialty_name,
                service_name,
                qty_prev_year,
                qty_curr_year,
                (qty_curr_year - qty_prev_year) AS absolute_growth,
                CASE 
                    WHEN qty_prev_year = 0 AND qty_curr_year > 0 THEN 100.0
                    WHEN qty_prev_year = 0 THEN 0.0
                    ELSE ROUND((qty_curr_year - qty_prev_year) * 100.0 / qty_prev_year, 2)
                END AS growth_percent,
                ROUND(
                    qty_curr_year * (1 + NVL((qty_curr_year - qty_prev_year) / NULLIF(qty_prev_year, 0), 0))
                ) AS forecast_next_year,
                revenue_curr_year
            FROM yearly_stats
            ORDER BY growth_percent DESC, qty_curr_year DESC;
    END report_service_trends;

END PKG_ADMIN;
/
