SET SERVEROUTPUT ON
SET LINESIZE 180
SET PAGESIZE 100
COLUMN table_name FORMAT A24
COLUMN setting FORMAT A35
COLUMN scan_type FORMAT A26
COLUMN object_name FORMAT A24
COLUMN query_start FORMAT A30

SELECT SYS_CONTEXT('USERENV','CON_NAME') AS pdb, name || '=' || value AS setting
FROM v$parameter WHERE name IN ('inmemory_size','inmemory_query');

SELECT t.table_name, t.inmemory, NVL(i.populate_status,'ABSENT') AS im_status,
       i.bytes_not_populated AS missing_bytes,
       ROUND(i.bytes/1048576,2) AS segment_mb,
       ROUND(i.inmemory_size/1048576,2) AS im_mb,
       i.inmemory_compression
FROM dba_tables t
LEFT JOIN v$im_segments i ON i.owner=t.owner AND i.segment_name=t.table_name
WHERE t.owner='CLINIC_CORE' AND t.table_name IN
 ('APPOINTMENTS','APPOINTMENT_SERVICES','PAYMENTS','DOCTORS','SPECIALTIES','SERVICES')
ORDER BY t.table_name;

SELECT 'APPOINTMENTS' AS table_name, COUNT(*) AS rows_now FROM clinic_core.appointments
UNION ALL SELECT 'APPOINTMENT_SERVICES', COUNT(*) FROM clinic_core.appointment_services
UNION ALL SELECT 'PAYMENTS', COUNT(*) FROM clinic_core.payments;


DECLARE
    a NUMBER; b NUMBER; x NUMBER; y NUMBER;
    r NUMBER; u NUMBER; v NUMBER;
    FUNCTION im RETURN NUMBER IS
        n NUMBER;
    BEGIN
        SELECT SUM(value) INTO n
        FROM v$mystat JOIN v$statname USING(statistic#)
        WHERE name='IM scan rows';
        IF n IS NULL THEN RAISE_APPLICATION_ERROR(-20101,'Missing IM scan rows'); END IF;
        RETURN n;
    END;
BEGIN
    DBMS_OUTPUT.PUT_LINE('Test | off_ms | on_ms | speedup | IM rows off | IM rows on');
    FOR j IN 1..4 LOOP
        x:=0; y:=0; u:=0; v:=0;
        FOR i IN 1..12 LOOP
            r:=im;
            IF MOD(i,4) IN (0,1) THEN
                a:=clinic_core.fn_compare_im(j,0);
                IF i>4 THEN x:=x+a; u:=u+im-r; END IF;
            ELSE
                b:=clinic_core.fn_compare_im(j,1);
                IF i>4 THEN y:=y+b; v:=v+im-r; END IF;
            END IF;
        END LOOP;
        DBMS_OUTPUT.PUT_LINE(j||' | '||ROUND(x/4,2)||' | '||ROUND(y/4,2)||
            ' | '||ROUND(x/NULLIF(y,0),2)||' | '||u||' | '||v);
        IF u<>0 OR v=0 THEN
            DBMS_OUTPUT.PUT_LINE('WARNING: IM scan contrast not confirmed for this test.');
        END IF;
    END LOOP;
END;
/


SELECT SUBSTR(q.sql_text,1,27) AS query_start, q.sql_id, q.child_number,
       p.operation||' '||p.options AS scan_type, p.object_name, p.cost, q.executions
FROM v$sql q JOIN v$sql_plan p
  ON p.sql_id=q.sql_id AND p.child_number=q.child_number AND p.child_address=q.child_address
WHERE q.program_id=(SELECT object_id FROM dba_objects
                    WHERE owner='CLINIC_CORE' AND object_name='FN_COMPARE_IM'
                      AND object_type='FUNCTION')
  AND p.operation IN ('TABLE ACCESS','INDEX')
ORDER BY 1,2,3,p.id;
