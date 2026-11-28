/**
 * @file de_learn.c
 * @brief Custom-Benutzerbefehle der Web-UI (M5Stack CoreBasic) -> CWSL-Lernfunktionen.
 */
#include <stdbool.h>
#include "FreeRTOS.h"
#include "task.h"
#include "ci_log.h"
#include "de_learn.h"
#include "cwsl_manage.h"
#include "cwsl_template_manager.h"
#include "system_msg_deal.h"
#include "command_info.h"
#include "voice_module_uart_protocol.h"

/* bereitgestellt von cwsl_app_sample1.c */
extern int  cwsl_app_reg_word_slot(int slot);   /* -1 = Weckwort, 0..7 = Kommando-Slot */
extern void cwsl_app_exit_reg(void);

/**
 * DE-ASR: Ersatzimplementierung fuer cwsl_tm_get_tpl_index — das Symbol fehlt
 * im vorgebauten libcwsl.a dieses SDK-Spiegels. Nutzt die oeffentlichen
 * Template-Manager-APIs. group_id wird nicht gefiltert (wir arbeiten nur mit
 * Gruppe 0), dafuer ueber die eindeutige cmd_id.
 */
int cwsl_tm_get_tpl_index(uint16_t group_id, uint32_t cmd_id)
{
    uint8_t idx[CWSL_MAX_TPL_NUM];
    int n = cwsl_tm_get_words_index(idx, (int)sizeof(idx), (uint16_t)-1, ALL_WORD);
    for (int i = 0; i < n; i++)
    {
        if (cwsl_tm_get_tpl_cmd_id_by_index((int)idx[i]) == cmd_id)
        {
            return (int)idx[i];
        }
    }
    return -1;
}

void de_learn_notify(uint8_t event)
{
    vmup_send_notify(event);
}

void de_learn_send_ack(uint8_t seq, uint8_t cmd, uint8_t err, const uint8_t *extra, uint8_t extra_len)
{
    uint8_t data[4];
    uint8_t len = 1;

    data[0] = err;
    if (extra && extra_len && extra_len <= 3)
    {
        for (uint8_t i = 0; i < extra_len; i++)
        {
            data[1 + i] = extra[i];
        }
        len = 1 + extra_len;
    }
    vmup_send_user_ack(seq, cmd, data, len);
}

int de_learn_user_cmd(sys_msg_com_data_t *msg)
{
    switch (msg->msg_cmd)
    {
    case DE_CMD_LEARN_WAKE:
    {
        int r = cwsl_app_reg_word_slot(-1);
        de_learn_send_ack(msg->msg_seq, msg->msg_cmd, (r == 0) ? 0 : 1, NULL, 0);
        if (r != 0)
        {
            de_learn_notify(DE_EV_SLOT_FULL);
        }
        return 1;
    }
    case DE_CMD_LEARN_CMD:
    {
        uint8_t slot = msg->msg_data[0];
        int r;
        if (slot >= DE_CMD_SLOT_COUNT)
        {
            de_learn_send_ack(msg->msg_seq, msg->msg_cmd, 2, NULL, 0);
            return 1;
        }
        r = cwsl_app_reg_word_slot((int)slot);
        de_learn_send_ack(msg->msg_seq, msg->msg_cmd, (r == 0) ? 0 : 1, NULL, 0);
        if (r != 0)
        {
            de_learn_notify(DE_EV_SLOT_FULL);
        }
        return 1;
    }
    case DE_CMD_DELETE_ALL:
    {
        int r = cwsl_delete_word((uint32_t)-1, (uint16_t)-1, ALL_WORD);
        de_learn_send_ack(msg->msg_seq, msg->msg_cmd, (r == 0) ? 0 : 1, NULL, 0);
        de_learn_notify(DE_EV_DELETE_DONE);
        return 1;
    }
    case DE_CMD_GET_STATUS:
    {
        uint8_t st[3];
        st[0] = (uint8_t)cwsl_tm_get_reg_tpl_number(WAKEUP_WORD);
        st[1] = (uint8_t)cwsl_tm_get_reg_tpl_number(CMD_WORD);
        st[2] = (uint8_t)cwsl_tm_get_left_tpl_number();
        de_learn_send_ack(msg->msg_seq, msg->msg_cmd, 0, st, 3);
        return 1;
    }
    case DE_CMD_EXIT_LEARN:
    {
        cwsl_app_exit_reg();
        de_learn_send_ack(msg->msg_seq, msg->msg_cmd, 0, NULL, 0);
        de_learn_notify(DE_EV_LEARN_EXITED);
        return 1;
    }
    case DE_CMD_FORCE_WAKE:
    {
        enter_wakeup_deal(EXIT_WAKEUP_TIME, INVALID_HANDLE);
        de_learn_send_ack(msg->msg_seq, msg->msg_cmd, 0, NULL, 0);
        return 1;
    }
    default:
        return 0;
    }
}
