CREATE OR REPLACE PACKAGE PKG_DOCTOR AS
    PROCEDURE get_personal_schedule(
        p_doctor_id IN  NUMBER,
        p_date_from IN  DATE,
        p_date_to   IN  DATE,
        p_cursor    OUT SYS_REFCURSOR
    );

    PROCEDURE get_specialty_services(p_doctor_id IN NUMBER, p_cursor OUT SYS_REFCURSOR);

    PROCEDURE add_rendered_service(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_service_id     IN NUMBER,
        p_quantity       IN NUMBER DEFAULT 1
    );

    PROCEDURE remove_rendered_service(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_service_id     IN NUMBER
    );

    PROCEDURE complete_appointment(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_complaints     IN VARCHAR2,
        p_diagnosis      IN VARCHAR2,
        p_prescriptions  IN VARCHAR2,
        p_analyses_json  IN CLOB DEFAULT NULL
    );

    PROCEDURE mark_no_show(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER
    );

    PROCEDURE get_patient_medical_card(
        p_patient_id IN  NUMBER,
        p_cursor     OUT SYS_REFCURSOR
    );

    PROCEDURE update_medical_record(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_complaints     IN VARCHAR2,
        p_diagnosis      IN VARCHAR2,
        p_prescriptions  IN VARCHAR2,
        p_analyses_json  IN CLOB DEFAULT NULL,
        p_replace_analyses IN NUMBER DEFAULT 0
    );

    PROCEDURE get_appointment_services(
        p_appointment_id IN  NUMBER,
        p_cursor         OUT SYS_REFCURSOR
    );

    PROCEDURE search_patients(
        p_search_query IN  VARCHAR2 DEFAULT NULL,
        p_cursor       OUT SYS_REFCURSOR
    );
END PKG_DOCTOR;



CREATE OR REPLACE PACKAGE BODY PKG_DOCTOR AS

    PROCEDURE get_personal_schedule(
        p_doctor_id IN  NUMBER,
        p_date_from IN  DATE,
        p_date_to   IN  DATE,
        p_cursor    OUT SYS_REFCURSOR
    ) IS
        v_now TIMESTAMP := CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP);
    BEGIN
        OPEN p_cursor FOR
            SELECT appointment_id, slot_start, cabinet_number,
                   CASE WHEN status = 'AVAILABLE' AND slot_start <= v_now
                        THEN 'EXPIRED' ELSE status END AS status,
                   CASE WHEN status = 'BOOKED' AND slot_start <= v_now
                        THEN 1 ELSE 0 END AS can_conduct,
                   patient_id, patient_name, policy_number, specialty_id, specialty_name
            FROM V_SCHEDULE_DETAILS
            WHERE doctor_id = p_doctor_id
              AND slot_start >= CAST(TRUNC(p_date_from) AS TIMESTAMP)
              AND slot_start <  CAST(TRUNC(p_date_to) + 1 AS TIMESTAMP)
            ORDER BY slot_start;
    END get_personal_schedule;

    PROCEDURE get_specialty_services(p_doctor_id IN NUMBER, p_cursor OUT SYS_REFCURSOR) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT s.service_id, s.service_name, s.price
            FROM SERVICES s
            JOIN DOCTORS d ON d.specialty_id = s.specialty_id
            WHERE d.doctor_id = p_doctor_id
            ORDER BY s.service_name;
    END get_specialty_services;

    PROCEDURE lock_editable_visit(p_doctor_id IN NUMBER, p_appointment_id IN NUMBER) IS
        v_doc_id APPOINTMENTS.doctor_id%TYPE;
        v_status APPOINTMENTS.status%TYPE;
        v_slot_start APPOINTMENTS.slot_start%TYPE;
    BEGIN
        SELECT doctor_id, status, slot_start INTO v_doc_id, v_status, v_slot_start
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF p_doctor_id IS NULL OR v_doc_id <> p_doctor_id THEN
            RAISE_APPLICATION_ERROR(-20030, 'Изменять услуги может только врач, за которым закреплён приём.');
        END IF;

        IF v_status <> 'BOOKED' THEN
            RAISE_APPLICATION_ERROR(-20031, 'Изменять услуги можно только для записанного незавершённого приёма.');
        END IF;

        IF v_slot_start > CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP) THEN
            RAISE_APPLICATION_ERROR(-20055, 'Время начала приёма ещё не наступило.');
        END IF;
    END lock_editable_visit;

    PROCEDURE add_rendered_service(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_service_id     IN NUMBER,
        p_quantity       IN NUMBER DEFAULT 1
    ) IS
        v_price SERVICES.price%TYPE;
        v_service_specialty SERVICES.specialty_id%TYPE;
        v_doctor_specialty DOCTORS.specialty_id%TYPE;
    BEGIN
        IF p_quantity IS NULL OR p_quantity < 1 OR p_quantity <> TRUNC(p_quantity) THEN
            RAISE_APPLICATION_ERROR(-20058, 'Количество услуг должно быть положительным целым числом.');
        END IF;

        lock_editable_visit(p_doctor_id, p_appointment_id);

        SELECT price, specialty_id INTO v_price, v_service_specialty
        FROM SERVICES
        WHERE service_id = p_service_id;

        SELECT specialty_id INTO v_doctor_specialty
        FROM DOCTORS WHERE doctor_id = p_doctor_id
        FOR UPDATE;

        IF v_service_specialty <> v_doctor_specialty THEN
            RAISE_APPLICATION_ERROR(-20062, 'Врач может добавлять только услуги своей специальности.');
        END IF;

        MERGE INTO APPOINTMENT_SERVICES aps
        USING DUAL
        ON (aps.appointment_id = p_appointment_id AND aps.service_id = p_service_id)
        WHEN MATCHED THEN
            UPDATE SET aps.quantity = aps.quantity + p_quantity
        WHEN NOT MATCHED THEN
            INSERT (appointment_id, service_id, quantity, current_price)
            VALUES (p_appointment_id, p_service_id, p_quantity, v_price);

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20032, 'Приём или услуга не найдены.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END add_rendered_service;

    PROCEDURE remove_rendered_service(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_service_id     IN NUMBER
    ) IS
    BEGIN
        lock_editable_visit(p_doctor_id, p_appointment_id);

        DELETE FROM APPOINTMENT_SERVICES
        WHERE appointment_id = p_appointment_id AND service_id = p_service_id;

        IF SQL%ROWCOUNT = 0 THEN
            RAISE_APPLICATION_ERROR(-20057, 'Указанная услуга в приёме не найдена.');
        END IF;

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20032, 'Приём не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END remove_rendered_service;

    PROCEDURE complete_appointment(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_complaints     IN VARCHAR2,
        p_diagnosis      IN VARCHAR2,
        p_prescriptions  IN VARCHAR2,
        p_analyses_json  IN CLOB DEFAULT NULL
    ) IS
        v_doc_id       APPOINTMENTS.doctor_id%TYPE;
        v_status       APPOINTMENTS.status%TYPE;
        v_slot_start   APPOINTMENTS.slot_start%TYPE;
        v_services_cnt NUMBER;
    BEGIN
        SELECT doctor_id, status, slot_start INTO v_doc_id, v_status, v_slot_start
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF v_doc_id <> p_doctor_id THEN
            RAISE_APPLICATION_ERROR(-20033, 'Завершить приём может только врач, за которым закреплён слот.');
        END IF;

        IF v_status <> 'BOOKED' THEN
            RAISE_APPLICATION_ERROR(-20034, 'Завершить можно только приём в статусе BOOKED.');
        END IF;

        IF v_slot_start > CAST(SYSTIMESTAMP AT TIME ZONE 'Europe/Minsk' AS TIMESTAMP) THEN
            RAISE_APPLICATION_ERROR(-20055, 'Время начала приёма ещё не наступило.');
        END IF;

        SELECT COUNT(*) INTO v_services_cnt
        FROM APPOINTMENT_SERVICES
        WHERE appointment_id = p_appointment_id;

        IF v_services_cnt = 0 THEN
            RAISE_APPLICATION_ERROR(-20035, 'Перед завершением приёма необходимо зафиксировать хотя бы одну оказанную услугу.');
        END IF;

        UPDATE APPOINTMENTS
        SET status = 'COMPLETED'
        WHERE appointment_id = p_appointment_id;

        INSERT INTO MEDICAL_RECORDS (appointment_id, complaints, diagnosis, prescriptions, analyses_results)
        VALUES (
            p_appointment_id,
            p_complaints,
            p_diagnosis,
            p_prescriptions,
            CASE WHEN p_analyses_json IS NOT NULL AND LENGTH(TRIM(p_analyses_json)) > 0 
                 THEN JSON(p_analyses_json) 
                 ELSE NULL 
            END
        );

        COMMIT;
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20032, 'Приём не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END complete_appointment;

    PROCEDURE mark_no_show(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER
    ) IS
        v_doc_id APPOINTMENTS.doctor_id%TYPE;
    BEGIN
        SELECT doctor_id INTO v_doc_id
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id
        FOR UPDATE;

        IF v_doc_id <> p_doctor_id THEN
            RAISE_APPLICATION_ERROR(-20054, 'Отметить неявку может только врач, за которым закреплён слот.');
        END IF;

        PKG_REGISTRAR.mark_no_show(p_appointment_id);
    EXCEPTION
        WHEN NO_DATA_FOUND THEN
            ROLLBACK;
            RAISE_APPLICATION_ERROR(-20032, 'Приём не найден.');
        WHEN OTHERS THEN
            ROLLBACK;
            RAISE;
    END mark_no_show;

    PROCEDURE get_patient_medical_card(
        p_patient_id IN  NUMBER,
        p_cursor     OUT SYS_REFCURSOR
    ) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT record_id, appointment_id, visit_date, patient_id, patient_name,
                   birth_date, policy_number, doctor_id, doctor_name, specialty_name,
                   complaints, diagnosis, prescriptions, analyses_json
            FROM V_PATIENT_MEDICAL_CARD
            WHERE patient_id = p_patient_id
            ORDER BY visit_date DESC;
    END get_patient_medical_card;

    PROCEDURE update_medical_record(
        p_doctor_id      IN NUMBER,
        p_appointment_id IN NUMBER,
        p_complaints     IN VARCHAR2,
        p_diagnosis      IN VARCHAR2,
        p_prescriptions  IN VARCHAR2,
        p_analyses_json  IN CLOB DEFAULT NULL,
        p_replace_analyses IN NUMBER DEFAULT 0
    ) IS
        v_doc_id APPOINTMENTS.doctor_id%TYPE;
        v_status APPOINTMENTS.status%TYPE;
    BEGIN
        SELECT doctor_id, status INTO v_doc_id, v_status
        FROM APPOINTMENTS
        WHERE appointment_id = p_appointment_id;

        IF v_doc_id <> p_doctor_id THEN
            RAISE_APPLICATION_ERROR(-20036, 'Обновлять медицинскую карту может только врач, проводивший данный приём.');
        END IF;

        IF v_status <> 'COMPLETED' THEN
            RAISE_APPLICATION_ERROR(-20037, 'Запись в медкарте доступна только для приёма в статусе COMPLETED.');
        END IF;

        UPDATE MEDICAL_RECORDS
        SET complaints       = p_complaints,
            diagnosis        = p_diagnosis,
            prescriptions    = p_prescriptions,
            analyses_results = CASE WHEN p_analyses_json IS NOT NULL AND LENGTH(TRIM(p_analyses_json)) > 0
                                    THEN JSON(p_analyses_json)
                                    WHEN p_replace_analyses = 1 THEN NULL
                                    ELSE analyses_results
                               END
        WHERE appointment_id = p_appointment_id;

        IF SQL%ROWCOUNT = 0 THEN
            INSERT INTO MEDICAL_RECORDS (appointment_id, complaints, diagnosis, prescriptions, analyses_results)
            VALUES (
                p_appointment_id,
                p_complaints,
                p_diagnosis,
                p_prescriptions,
                CASE WHEN p_analyses_json IS NOT NULL AND LENGTH(TRIM(p_analyses_json)) > 0 
                     THEN JSON(p_analyses_json) 
                     ELSE NULL 
                END
            );
        END IF;

        COMMIT;
    END update_medical_record;

    PROCEDURE get_appointment_services(
        p_appointment_id IN  NUMBER,
        p_cursor         OUT SYS_REFCURSOR
    ) IS
    BEGIN
        OPEN p_cursor FOR
            SELECT aps.appointment_service_id, aps.appointment_id, aps.service_id,
                   s.service_name, aps.quantity, aps.current_price,
                   (aps.quantity * aps.current_price) AS line_total
            FROM APPOINTMENT_SERVICES aps
            JOIN SERVICES s ON aps.service_id = s.service_id
            WHERE aps.appointment_id = p_appointment_id
            ORDER BY aps.appointment_service_id;
    END get_appointment_services;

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

END PKG_DOCTOR;
