#ifndef LED_H_
#define LED_H_

/*User LED LD2 on PA5*/

void led_init(void);
void led_on(void);
void led_off(void);
void led_toggle(void);

/*Non-blocking blink: `count` on/off cycles, 2 s per step, LED starts ON now*/
void led_blink_start(int count);
/*Call every main-loop iteration; toggles the LED on schedule*/
void led_blink_poll(void);

#endif /* LED_H_ */
