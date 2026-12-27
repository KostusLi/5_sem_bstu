CREATE OR REPLACE PACKAGE PKG_REGISTRAR AS
    PROCEDURE register_patient(
        p_full_name     IN  VARCHAR2,
        p_birth_date    IN  DATE,
        p_phone         IN  VARCHAR2,
        p_policy_number IN  VARCHAR2,
        p_patient_id    OUT NUMBER
    );

    PROCEDURE search_patients(
        p_search_query IN  VARCHAR2 DEFAULT NULL,
        p_cursor       OUT SYS_REFCURSOR
    );

    PROCEDURE book_appointment(
        p_appointment_id IN NUMBER,
        p_patient_id     IN NUMBER
    );

    PROCEDURE cancel_appointment(p_appointment_id IN NUMBER);
    PROCEDURE withdraw_slot(p_appointment_id IN NUMBER);
    PROCEDURE restore_slot(p_appointment_id IN NUMBER);
    PROCEDURE mark_no_show(p_appointment_id IN NUMBER);

    PROCEDURE create_invoice(
        p_appointment_id   IN  NUMBER,
        p_discount_percent IN  NUMBER DEFAULT 0,
        p_payment_id       OUT NUMBER
    );

    PROCEDURE confirm_payment(p_payment_id IN NUMBER);

    PROCEDURE get_invoices(
        p_patient_id IN  NUMBER DEFAULT NULL,
        p_status     IN  VARCHAR2 DEFAULT NULL,
        p_cursor     OUT SYS_REFCURSOR
    );

    PROCEDURE get_unbilled_appointments(p_cursor OUT SYS_REFCURSOR);
END PKG_REGISTRAR;



CREATE OR REPLACE PACKAGE BODY PKG_REGISTRAR AS

    PROCEDURE register_patient(
        p_full_name     IN  VARCHAR2,
        p_birth_date    IN  DATE,
        p_phone         IN  VARCHAR2,
        p_policy_number IN  VARCHAR2,
        p_patient_id    OUT NUMBER
    ) IS
        v_passport_id VARCHAR2(30) := UPPER(TRIM(p_policy_number));
    BEGIN
        IF p_full_name IS NULL OR LENGTH(TRIM(p_full_name)) < 3 THEN
            RAISE_APPLICATION_ERROR(-20051, 'Необходимо указать корректное ФИО пациента.');
        END IF;

        IF p_birth_date > TRUNC(SYSDATE) THEN
            RAISE_APPLICATION_ERROR(-20040, 'Дата рождения пациента не может быть позже текущей даты.');
        END IF;

        IF v_passport_id IS NULL OR NOT REGEXP_LIKE(v_passport_id, '^[0-9A-Z]{14}$') THEN
            RAISE_APPLICATION_ERROR(-20050, 'Идентификационный номер паспорта должен состоять из 14 латинских букв и цифр.');
        END IF;

        INSERT INTO PATIENTS (full_name, birth_date, phone, policy_number, registered_at)
        VALUES (TRIM(p_full_name), TRUNC(p_birth_date), TRIM(p_phone), v_passport_id, SYSDATE)
        RETURNING patient_id INTO p_patient_id;

        COMMIT;
    EXCEPTION
        WHEN DUP_VAL_ON_INDEX THEN
            RAISE_APPLICATION_ERROR(-20041, 'Пациент с таким идентификационным номером паспорта уже зарегистрирован.');
    END register_patient;

    PROCEDURE search_patients(
        p_search_query IN  VARCHAR2 DEFAULT NULL,
        p_cursor       OUT SYS_REFCURSOR
    ) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT patient_id, full_name, birth_date, phone, policy_number, registered_at
            FROM PATIENTS
            WHERE p_search_query IS NULL
               OR LOWER(full_name) LIKE '%' || LOWER(TRIM(p_search_query)) || '%'
               OR LOWER(policy_number) LIKE '%' || LOWER(TRIM(p_search_query)) || '%'
            ORDER BY patient_id DESC
            FETCH FIRST 100 ROWS ONLY;
    END search_patients;

    PROCEDURE book_appointment(
        p_appointment_id IN NUMBER,
        p_patient_id     IN NUMBER
    ) IS
        v_status APPOINTMENTS.status%TYPE;
        v_slot_start APPOINTMENTS.slot_start%TYPE;
        v_doctor_id APPOINTMENTS.doctor_id%TYPE;
        v_pat_id PATIENTS.patient_id%TYPE;
        v_day APPOINTMENTS.slot_start%TYPE;
        v_visits NUMBER;
    BEGIN
        SELECT patient_id INTO v_pat_id
        FROM PATIENTS
        WHERE patient_id = p_patient_id;

        SELECT status, slot_start, doctor_id INTO v_status, v_slot_start, v_doctor_id
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF v_status <> 'AVAILABLE' THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20042, 'Выбранный слот уже занят или снят с расписания.');
        END IF;

        SELECT doctor_id INTO v_doctor_id
        FROM DOCTORS WHERE doctor_id = v_doctor_id
        FOR UPDATE;

        IF v_slot_start <= CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP) THEN
            RAISE_APPLICATION_ERROR(-20052, 'Нельзя записать пациента на прошедшее время.');
        END IF;

        v_day := CAST(TRUNC(CAST(v_slot_start AS DATE)) AS TIMESTAMP);
        SELECT COUNT(*) INTO v_visits
        FROM APPOINTMENTS
        WHERE doctor_id = v_doctor_id AND patient_id = p_patient_id
          AND slot_start >= v_day AND slot_start < v_day + INTERVAL '1' DAY;

        IF v_visits > 0 THEN
            RAISE_APPLICATION_ERROR(-20061, 'У пациента уже есть запись к этому врачу на выбранный день.');
        END IF;

        UPDATE APPOINTMENTS
        SET patient_id = p_patient_id,
            status     = 'BOOKED'
        WHERE appointment_id = p_appointment_id;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20043, 'Указанный слот расписания или пациент не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END book_appointment;

    PROCEDURE cancel_appointment(p_appointment_id IN NUMBER) IS
        v_status APPOINTMENTS.status%TYPE;
        v_service_count NUMBER;
    BEGIN
        SELECT status INTO v_status
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF v_status <> 'BOOKED' THEN
            RAISE_APPLICATION_ERROR(-20044, 'Отменить можно только запись в статусе BOOKED.');
        END IF;

        SELECT COUNT(*) INTO v_service_count
        FROM APPOINTMENT_SERVICES
        WHERE appointment_id = p_appointment_id;

        IF v_service_count > 0 THEN
            RAISE_APPLICATION_ERROR(-20059, 'Врач должен удалить услуги из приёма перед отменой записи.');
        END IF;

        UPDATE APPOINTMENTS
        SET patient_id = NULL,
            status     = 'AVAILABLE'
        WHERE appointment_id = p_appointment_id;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20043, 'Слот расписания не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END cancel_appointment;

    PROCEDURE withdraw_slot(p_appointment_id IN NUMBER) IS
        v_status APPOINTMENTS.status%TYPE;
        v_slot_start APPOINTMENTS.slot_start%TYPE;
    BEGIN
        SELECT status, slot_start INTO v_status, v_slot_start
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF v_status <> 'AVAILABLE' OR
           v_slot_start <= CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP) THEN
            RAISE_APPLICATION_ERROR(-20060, 'Снять с расписания можно только свободный будущий слот.');
        END IF;

        UPDATE APPOINTMENTS
        SET status = 'CANCELLED'
        WHERE appointment_id = p_appointment_id;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20043, 'Слот расписания не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END withdraw_slot;

    PROCEDURE restore_slot(p_appointment_id IN NUMBER) IS
        v_status APPOINTMENTS.status%TYPE;
        v_slot_start APPOINTMENTS.slot_start%TYPE;
    BEGIN
        SELECT status, slot_start INTO v_status, v_slot_start
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF v_status <> 'CANCELLED' OR
           v_slot_start <= CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP) THEN
            RAISE_APPLICATION_ERROR(-20063, 'Вернуть в расписание можно только снятый будущий слот.');
        END IF;

        UPDATE APPOINTMENTS
        SET status = 'AVAILABLE'
        WHERE appointment_id = p_appointment_id;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20043, 'Слот расписания не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END restore_slot;

    PROCEDURE mark_no_show(p_appointment_id IN NUMBER) IS
        v_status APPOINTMENTS.status%TYPE;
        v_slot_start APPOINTMENTS.slot_start%TYPE;
        v_services_cnt NUMBER;
    BEGIN
        SELECT status, slot_start INTO v_status, v_slot_start
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF v_status <> 'BOOKED' OR
           v_slot_start > CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP) THEN
            RAISE_APPLICATION_ERROR(-20053, 'Неявку можно отметить только для прошедшей записи на приём.');
        END IF;

        SELECT COUNT(*) INTO v_services_cnt
        FROM APPOINTMENT_SERVICES
        WHERE appointment_id = p_appointment_id;

        IF v_services_cnt > 0 THEN
            RAISE_APPLICATION_ERROR(-20056, 'Нельзя отметить неявку, если зафиксированы оказанные услуги.');
        END IF;

        UPDATE APPOINTMENTS
        SET status = 'NO_SHOW'
        WHERE appointment_id = p_appointment_id;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20043, 'Слот расписания не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END mark_no_show;

    PROCEDURE create_invoice(
        p_appointment_id   IN  NUMBER,
        p_discount_percent IN  NUMBER DEFAULT 0,
        p_payment_id       OUT NUMBER
    ) IS
        v_status       APPOINTMENTS.status%TYPE;
        v_total_amount NUMBER(10, 2);
    BEGIN
        SELECT status INTO v_status
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id;

        IF v_status <> 'COMPLETED' THEN
            RAISE_APPLICATION_ERROR(-20045, 'Счёт можно оформить только для завершённого приёма (COMPLETED).');
        END IF;

        SELECT NVL(SUM(current_price * quantity), 0)
        INTO v_total_amount
        FROM APPOINTMENT_SERVICES
        WHERE appointment_id = p_appointment_id;

        IF v_total_amount <= 0 THEN
            RAISE_APPLICATION_ERROR(-20046, 'По данному приёму не зафиксировано платных услуг.');
        END IF;

        INSERT INTO PAYMENTS (appointment_id, amount, discount_percent, payment_date, status)
        VALUES (p_appointment_id, v_total_amount, NVL(p_discount_percent, 0), NULL, 'UNPAID')
        RETURNING payment_id INTO p_payment_id;

        COMMIT;
    EXCEPTION
        WHEN DUP_VAL_ON_INDEX THEN
            RAISE_APPLICATION_ERROR(-20047, 'Счёт по данному приёму уже оформлен.');
        WHEN NO_DATA_FOUND THEN
            RAISE_APPLICATION_ERROR(-20043, 'Приём не найден.');
    END create_invoice;

    PROCEDURE confirm_payment(p_payment_id IN NUMBER) IS
        v_status PAYMENTS.status%TYPE;
    BEGIN
        SELECT status INTO v_status
        FROM PAYMENTS
        WHERE payment_id = p_payment_id
        FOR UPDATE;

        IF v_status = 'PAID' THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20048, 'Данный счёт уже оплачен.');
        END IF;

        UPDATE PAYMENTS
        SET status       = 'PAID',
            payment_date = SYSDATE
        WHERE payment_id = p_payment_id;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20049, 'Счёт не найден.');
    END confirm_payment;

    PROCEDURE get_invoices(
        p_patient_id IN  NUMBER DEFAULT NULL,
        p_status     IN  VARCHAR2 DEFAULT NULL,
        p_cursor     OUT SYS_REFCURSOR
    ) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT payment_id, appointment_id, slot_start, patient_id, patient_name,
                   policy_number, doctor_name, specialty_name, amount,
                   discount_percent, final_amount, payment_date, payment_status
            FROM V_BILLING_DETAILS
            WHERE (p_patient_id IS NULL OR patient_id = p_patient_id)
              AND (p_status IS NULL OR payment_status = UPPER(TRIM(p_status)))
            ORDER BY payment_id DESC
            FETCH FIRST 100 ROWS ONLY;
    END get_invoices;

    PROCEDURE get_unbilled_appointments(p_cursor OUT SYS_REFCURSOR) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT 
                a.appointment_id,
                a.slot_start,
                p.patient_id,
                p.full_name AS patient_name,
                p.policy_number,
                u.full_name AS doctor_name,
                sp.specialty_name,
                NVL(SUM(aps.current_price * aps.quantity), 0) AS calculated_amount
            FROM APPOINTMENTS a
            JOIN PATIENTS p     ON a.patient_id = p.patient_id
            JOIN DOCTORS d      ON a.doctor_id = d.doctor_id
            JOIN USERS u        ON d.user_id = u.user_id
            JOIN SPECIALTIES sp ON d.specialty_id = sp.specialty_id
            JOIN APPOINTMENT_SERVICES aps ON a.appointment_id = aps.appointment_id
            LEFT JOIN PAYMENTS pay ON a.appointment_id = pay.appointment_id
            WHERE a.status = 'COMPLETED'
              AND pay.payment_id IS NULL
            GROUP BY a.appointment_id, a.slot_start, p.patient_id, p.full_name,
                     p.policy_number, u.full_name, sp.specialty_name
            ORDER BY a.appointment_id DESC
            FETCH FIRST 50 ROWS ONLY;
    END get_unbilled_appointments;

END PKG_REGISTRAR;
