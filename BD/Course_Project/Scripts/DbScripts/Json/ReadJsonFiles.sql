SELECT TO_CLOB(BFILENAME('DIR_CLINIC_JSON', 'pricelist_export.json'), NLS_CHARSET_ID('AL32UTF8')) AS json_content 
FROM DUAL;

SELECT TO_CLOB(BFILENAME('DIR_CLINIC_JSON', 'medical_cards_export.json'), NLS_CHARSET_ID('AL32UTF8')) AS json_content 
FROM DUAL;