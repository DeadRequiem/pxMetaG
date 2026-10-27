// The codec's calls by frequency: the script's radio command lists them (b the usual calls, o calls that replace or
// remove them), and the codec asks for the call of the frequency tuned.
#include "sdk.h"

typedef struct {
    int freq;                           // 0 a free entry
    int call;                           // the call's word in RADIO.DAT: sectors - 1 in the top byte, its offset
} radio_call_entry;

radio_call_entry radio_calls_base[8];
radio_call_entry radio_calls_over[8];

void radio_calls_clear(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        radio_calls_base[i].freq = 0;
        radio_calls_over[i].freq = 0;
    }
}

void radio_calls_reset(void)
{
    radio_calls_clear();
}

// The entry of a frequency, else the first free one, else 0 (RADIO CALL OVER).
radio_call_entry *radio_calls_find(radio_call_entry *table, int freq)
{
    int i;
    int k;

    k = -1;
    for (i = 7; i >= 0; i--) {
        if (table[i].freq == freq) {
            k = i;
            break;
        }
        if (table[i].freq == 0) {
            k = i;
        }
    }
    if (k < 0) {
        printf("RADIO CALL OVER!!\n");
        return 0;
    }
    return &table[k];
}

// Sets a frequency's call in a table; a negative call frees the entry.
void radio_calls_set(radio_call_entry *table, int freq, int call)
{
    radio_call_entry *e;

    e = radio_calls_find(table, freq);
    if (e) {
        if (call >= 0) {
            e->freq = freq;
            e->call = call;
        } else {
            e->freq = 0;
            e->call = 0;
        }
    }
}

void radio_calls_set_base(int freq, int call)
{
    radio_calls_set(radio_calls_base, freq, call);
}

void radio_calls_set_over(int freq, int call)
{
    radio_calls_set(radio_calls_over, freq, call);
}

// The call of a frequency, the replacing table first; -1 if none.
int radio_calls_get(int freq)
{
    radio_call_entry *e;

    e = radio_calls_find(radio_calls_over, freq);
    if (e && e->freq == freq) {
        return e->call;
    }
    e = radio_calls_find(radio_calls_base, freq);
    if (e && e->freq == freq) {
        return e->call;
    }
    return -1;
}
