ALTER TABLE APPOINTMENTS ADD CONSTRAINT chk_appointments_status_v2
    CHECK (status IN ('AVAILABLE', 'BOOKED', 'COMPLETED', 'CANCELLED', 'NO_SHOW'));

ALTER TABLE APPOINTMENTS ADD CONSTRAINT chk_appointments_patient_v2
    CHECK (
        (status IN ('AVAILABLE', 'CANCELLED') AND patient_id IS NULL) OR
        (status IN ('BOOKED', 'COMPLETED', 'NO_SHOW') AND patient_id IS NOT NULL)
    );

ALTER TABLE APPOINTMENTS DROP CONSTRAINT chk_appointments_status;
ALTER TABLE APPOINTMENTS DROP CONSTRAINT chk_appointments_patient_state;
ALTER TABLE APPOINTMENTS RENAME CONSTRAINT chk_appointments_status_v2 TO chk_appointments_status;
ALTER TABLE APPOINTMENTS RENAME CONSTRAINT chk_appointments_patient_v2 TO chk_appointments_patient_state;
