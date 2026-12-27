CREATE OR REPLACE PACKAGE PKG_JSON_IO AS
    PROCEDURE export_pricelist_to_file(
        p_filename IN VARCHAR2 DEFAULT 'pricelist_export.json'
    );

    PROCEDURE export_medcards_to_file(
        p_patient_id IN NUMBER DEFAULT NULL,
        p_filename   IN VARCHAR2 DEFAULT 'medical_cards_export.json',
        p_date_from  IN DATE DEFAULT NULL,
        p_date_to    IN DATE DEFAULT NULL
    );

    PROCEDURE import_pricelist_from_clob(
        p_json_data      IN  CLOB,
        p_processed_rows OUT NUMBER
    );

    PROCEDURE import_pricelist_from_file(
        p_filename       IN  VARCHAR2 DEFAULT 'pricelist_export.json',
        p_processed_rows OUT NUMBER
    );

    PROCEDURE get_json_file_content(
        p_filename  IN  VARCHAR2,
        p_json_clob OUT CLOB
    );
END PKG_JSON_IO;


CREATE OR REPLACE PACKAGE BODY PKG_JSON_IO AS

    PROCEDURE write_clob_to_file(p_filename IN VARCHAR2, p_content IN CLOB) IS
        v_file   UTL_FILE.FILE_TYPE;
        v_pos    INTEGER := 1;
        v_amount BINARY_INTEGER := 4000;
        v_len    INTEGER := NVL(DBMS_LOB.GETLENGTH(p_content), 0);
        v_buffer VARCHAR2(16000);
    BEGIN
        v_file := UTL_FILE.FOPEN('DIR_CLINIC_JSON', p_filename, 'wb', 32767);

        WHILE v_pos <= v_len LOOP
            DBMS_LOB.READ(p_content, v_amount, v_pos, v_buffer);
            UTL_FILE.PUT_RAW(
                v_file,
                UTL_I18N.STRING_TO_RAW(v_buffer, 'AL32UTF8'),
                TRUE
            );
            v_pos := v_pos + v_amount;
        END LOOP;

        UTL_FILE.FCLOSE(v_file);
    EXCEPTION
        WHEN OTHERS THEN
            IF UTL_FILE.IS_OPEN(v_file) THEN
                UTL_FILE.FCLOSE(v_file);
            END IF;
            RAISE;
    END write_clob_to_file;

    PROCEDURE export_pricelist_to_file(
        p_filename IN VARCHAR2 DEFAULT 'pricelist_export.json'
    ) IS
        v_json_clob CLOB;
    BEGIN
        SELECT JSON_SERIALIZE(
            JSON_OBJECT(
                'export_date' VALUE TO_CHAR(SYSDATE, 'YYYY-MM-DD HH24:MI:SS'),
                'clinic'      VALUE 'Medical Clinic DB',
                'services'    VALUE JSON_ARRAYAGG(
                    JSON_OBJECT(
                        'service_id'     VALUE s.service_id,
                        'specialty_name' VALUE sp.specialty_name,
                        'service_name'   VALUE s.service_name,
                        'price'          VALUE s.price
                    ) ORDER BY sp.specialty_name, s.service_name
                    RETURNING CLOB
                )
                RETURNING CLOB
            ) RETURNING CLOB PRETTY
        )
        INTO v_json_clob
        FROM SERVICES s
        JOIN SPECIALTIES sp ON s.specialty_id = sp.specialty_id;

        write_clob_to_file(p_filename, v_json_clob);
    END export_pricelist_to_file;

    PROCEDURE export_medcards_to_file(
        p_patient_id IN NUMBER DEFAULT NULL,
        p_filename   IN VARCHAR2 DEFAULT 'medical_cards_export.json',
        p_date_from  IN DATE DEFAULT NULL,
        p_date_to    IN DATE DEFAULT NULL
    ) IS
        v_json_clob CLOB;
    BEGIN
        SELECT JSON_SERIALIZE(
            JSON_OBJECT(
                'export_date' VALUE TO_CHAR(SYSDATE, 'YYYY-MM-DD HH24:MI:SS'),
                'records'     VALUE COALESCE(JSON_ARRAYAGG(
                    JSON_OBJECT(
                        'record_id'        VALUE q.record_id,
                        'visit_date'       VALUE q.visit_date,
                        'patient_name'     VALUE q.patient_name,
                        'policy_number'    VALUE q.policy_number,
                        'doctor_name'      VALUE q.doctor_name,
                        'specialty'        VALUE q.specialty_name,
                        'complaints'       VALUE q.complaints,
                        'diagnosis'        VALUE q.diagnosis,
                        'prescriptions'    VALUE q.prescriptions,
                        'analyses_results' VALUE q.analyses_results
                        RETURNING CLOB
                    ) ORDER BY q.record_id DESC
                    RETURNING CLOB
                ), TO_CLOB('[]')) FORMAT JSON
                RETURNING CLOB
            ) RETURNING CLOB PRETTY
        )
        INTO v_json_clob
        FROM (
            SELECT 
                mr.record_id,
                TO_CHAR(a.slot_start, 'YYYY-MM-DD HH24:MI') AS visit_date,
                p.full_name     AS patient_name,
                p.policy_number AS policy_number,
                u.full_name     AS doctor_name,
                sp.specialty_name,
                mr.complaints,
                mr.diagnosis,
                mr.prescriptions,
                mr.analyses_results
            FROM MEDICAL_RECORDS mr
            JOIN APPOINTMENTS a ON mr.appointment_id = a.appointment_id
            JOIN PATIENTS p     ON a.patient_id = p.patient_id
            JOIN DOCTORS d      ON a.doctor_id = d.doctor_id
            JOIN USERS u        ON d.user_id = u.user_id
            JOIN SPECIALTIES sp ON d.specialty_id = sp.specialty_id
            WHERE (p_patient_id IS NULL OR p.patient_id = p_patient_id)
              AND (p_date_from IS NULL OR a.slot_start >= CAST(TRUNC(p_date_from) AS TIMESTAMP))
              AND (p_date_to IS NULL OR a.slot_start < CAST(TRUNC(p_date_to) + 1 AS TIMESTAMP))
        ) q;

        write_clob_to_file(p_filename, v_json_clob);
    END export_medcards_to_file;

    PROCEDURE import_pricelist_from_clob(
        p_json_data      IN  CLOB,
        p_processed_rows OUT NUMBER
    ) IS
        v_count NUMBER := 0;
    BEGIN
        MERGE INTO SPECIALTIES sp
        USING (
            SELECT MIN(TRIM(jt.specialty_name)) AS specialty_name
            FROM JSON_TABLE(p_json_data, '$.services[*]'
                COLUMNS (
                    specialty_name VARCHAR2(100) PATH '$.specialty_name'
                )
            ) jt
            WHERE TRIM(jt.specialty_name) IS NOT NULL
            GROUP BY UPPER(TRIM(jt.specialty_name))
        ) src
        ON (UPPER(sp.specialty_name) = UPPER(src.specialty_name))
        WHEN NOT MATCHED THEN
            INSERT (specialty_name) VALUES (src.specialty_name);

        MERGE INTO SERVICES s
        USING (
            SELECT 
                sp.specialty_id,
                TRIM(jt.service_name) AS service_name,
                jt.price
            FROM JSON_TABLE(p_json_data, '$.services[*]'
                COLUMNS (
                    specialty_name VARCHAR2(100) PATH '$.specialty_name',
                    service_name   VARCHAR2(200) PATH '$.service_name',
                    price          NUMBER(10, 2) PATH '$.price'
                )
            ) jt
            JOIN SPECIALTIES sp ON UPPER(sp.specialty_name) = UPPER(TRIM(jt.specialty_name))
            WHERE jt.service_name IS NOT NULL AND jt.price >= 0
        ) src
        ON (s.specialty_id = src.specialty_id AND UPPER(s.service_name) = UPPER(src.service_name))
        WHEN MATCHED THEN
            UPDATE SET s.price = src.price
        WHEN NOT MATCHED THEN
            INSERT (specialty_id, service_name, price)
            VALUES (src.specialty_id, src.service_name, src.price);

        v_count := SQL%ROWCOUNT;
        p_processed_rows := v_count;
        COMMIT;
    END import_pricelist_from_clob;

    PROCEDURE import_pricelist_from_file(
        p_filename       IN  VARCHAR2 DEFAULT 'pricelist_export.json',
        p_processed_rows OUT NUMBER
    ) IS
        v_clob CLOB;
    BEGIN
        get_json_file_content(p_filename, v_clob);
        import_pricelist_from_clob(v_clob, p_processed_rows);
    END import_pricelist_from_file;

    PROCEDURE get_json_file_content(
        p_filename  IN  VARCHAR2,
        p_json_clob OUT CLOB
    ) IS
        v_bfile       BFILE;
        v_dest_offset INTEGER := 1;
        v_src_offset  INTEGER := 1;
        v_lang_ctx    INTEGER := DBMS_LOB.DEFAULT_LANG_CTX;
        v_warning     INTEGER;
    BEGIN
        v_bfile := BFILENAME('DIR_CLINIC_JSON', p_filename);
        DBMS_LOB.FILEOPEN(v_bfile, DBMS_LOB.FILE_READONLY);
        DBMS_LOB.CREATETEMPORARY(p_json_clob, TRUE);

        DBMS_LOB.LOADCLOBFROMFILE(
            dest_lob     => p_json_clob,
            src_bfile    => v_bfile,
            amount       => DBMS_LOB.LOBMAXSIZE,
            dest_offset  => v_dest_offset,
            src_offset   => v_src_offset,
            bfile_csid   => NLS_CHARSET_ID('AL32UTF8'),
            lang_context => v_lang_ctx,
            warning      => v_warning
        );

        DBMS_LOB.FILECLOSE(v_bfile);
    EXCEPTION
        WHEN OTHERS THEN
            IF DBMS_LOB.FILEISOPEN(v_bfile) = 1 THEN
                DBMS_LOB.FILECLOSE(v_bfile);
            END IF;
            RAISE;
    END get_json_file_content;

END PKG_JSON_IO;
