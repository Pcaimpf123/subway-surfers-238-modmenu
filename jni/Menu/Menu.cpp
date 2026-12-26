#include "Includes/obfuscate.h"
#include "Menu/Menu.hpp"

void Init(JNIEnv *env, jobject thiz, jobject ctx, jobject title, jobject subtitle) {
    //Set sub title
    setText(env, title, OBFUSCATE("<b>地铁跑酷 2.38.0 辅助菜单</b>"));

    //Set sub title
    setText(env, subtitle, OBFUSCATE("<b><marquee><p style=\"font-size:30\">"
                                     "<p style=\"color:green;\">地铁跑酷 2.38.0 · 本地单机修改</p> | "
                                     "角色无敌 · 穿透金币 · 游戏变速(0.01-10.0x) · 货币最大(2147483647) | 仅修改本地资源</p>"
                                     "</marquee></b>"));

    //Toast
    Toast(env, ctx, OBFUSCATE("地铁跑酷 2.38.0 辅助菜单已加载"), ToastLength::LENGTH_LONG);
}

jstring Icon(JNIEnv *env, jobject thiz) {
    //Use https://www.base64encode.org/ to encode your image to base64
    return env->NewStringUTF(
            OBFUSCATE("iVBORw0KGgoAAAANSUhEUgAAAGAAAABgCAMAAADVRocKAAAAYFBMVEX////r+uzU9Nex6rVu2Xdl0QBjzQBgyQBcxhlEzk8bwykEvRMAvA9TrwBImgBGlQAAqgtDkAA+hQAAigcYdQMzbQArYQAAZwQXVQEJQgEYOwASMgAAMAEGHQABDwAAAAD1h05ZAAADCElEQVR42u2aa3OrIBCGEyt1ophYM22SNsn+/395jKBcZFlQ+HImO53Wofo+3FkWdrtAK7lh5S6lccSKFOIF91qZMO83mO3RqeQmhfwTXNZtrKrpc/DYeT1CfHgG0u6rEE2ovIaIzn4HwXaL61E1WfVYg0dk/wyR9gwmrMi+sDDC3hpS0YhDwMQAq+31dZ1RnyTst+pTtbRdXxBy6vsIafRxQp1IHyVs6P8OwiFbBWFFaBLqOwnY/HZig/0OD2y0b4CjeHql9GM6QiiDKkiIvZTkU6UDGAq42EXAKmjUPg2yINXYCzDDUYBdBHT9GiulRwE/KADMIqAtTACYF1CSLUwBKg/AKALeRf0AIAAfZAEQwNy84ocsgmeM6QCjm8YAihgAGFX0JACcnIWsKnqZDgDW4oCnBoDVAIYDIAWgJwA1NU+PU8URB4APIOsI3V9ok923CdDGsA8AM8Azs49in4AC2q2A7UtnmREwrgo8IwAk4J4bAG/AG/AG/AeAx+xIyb8/Yh7W3eov0FYZgOu0GFhucGX6qxLQ6c6sBMxOxPRkeLzAwgFqupbftsqnlb/+xm2CEzAn/rkAtzGipwN602lWgJ4CMBeALwAsBHCKARQLwIMEMC0vU+IDA+ibD8au8lsaUEUAZtd0cmYJAAydl4HqRZUAsCVgck4tQE8C2HEJ+HUD9vr2YEhuB2cWaABjYFcRuAFz4F5zZklA6wa0NkDtxiMB4wtLAHMAihlwn4Z6daUBVQVLQO8CmJtA9bp3qjBcawUAG6CHXEQRLAA22Zm+uxx3E6BXL+vbWDEUDIDuVmv6HoDwsz81/SZLMModSiiSr2v22UtcND+6AKIIz4wF2CXeJriCdikJF9eZTpk56piyCFjoNxWhyxy8zh1+51qka2GHNAcUnDhBy6i/mdDRJ12bainsJG31Qd3F277bCbGHmZd8+rIheLQ8jz4Pj5OPOxMvwxFrLyeU3hsJpvrKuw8lJxjbr1Z8qPsZVq+6qf8c8txrSXm/pUbV9+ku6Bxs7SYw6/8AI9vTvOkhXfwAAAAASUVORK5CYII="));
}

jstring IconWebViewData(JNIEnv *env, jobject thiz) {

    //WebView support GIF animation. Upload your image or GIF on imgur.com or other sites

    // From internet (Requires android.permission.INTERNET)
    // return env->NewStringUTF(OBFUSCATE("https://i.imgur.com/SujJ85j.gif"));

    // Base64 html:
    // return env->NewStringUTF("data:image/png;base64, <encoded base64 here>");

    // To disable it, return nullptr. It will use normal image above:
    // return nullptr

    //return env->NewStringUTF(OBFUSCATE_KEY("https://i.imgur.com/SujJ85j.gif", 'u'));
    return nullptr;
}

jobjectArray SettingsList(JNIEnv *env, jobject activityObject) {
    jobjectArray ret;

    const char *features[] = {
            OBFUSCATE("Category_Settings"),
            OBFUSCATE("-1_Toggle_Save feature preferences"), //-1 is checked on Preferences.java
            OBFUSCATE("-3_Toggle_Auto size vertically"),
            OBFUSCATE("Category_Menu"),
            OBFUSCATE("-6_Button_<font color='red'>Close settings</font>"),
    };

    int Total_Feature = (sizeof features /
                         sizeof features[0]); //Now you dont have to manually update the number everytime;
    ret = (jobjectArray)
            env->NewObjectArray(Total_Feature, env->FindClass(OBFUSCATE("java/lang/String")),
                                env->NewStringUTF(""));
    int i;
    for (i = 0; i < Total_Feature; i++)
        env->SetObjectArrayElement(ret, i, env->NewStringUTF(features[i]));

    return (ret);
}
