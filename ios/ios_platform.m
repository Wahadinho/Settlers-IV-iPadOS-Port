#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#include <unistd.h>
#include <SDL3/SDL.h>
#include "ios_platform.h"

static char ios_docs_dir[1024];

const char *ios_documents_path(void)
{
    if (!ios_docs_dir[0]) {
        NSArray<NSURL *> *urls = [[NSFileManager defaultManager] URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask];
        if (urls.count > 0) {
            snprintf(ios_docs_dir, sizeof(ios_docs_dir), "%s", urls.firstObject.path.UTF8String);
        }
    }
    return ios_docs_dir;
}

void ios_init(void)
{
    const char *docs = ios_documents_path();
    if (docs && docs[0]) {
        chdir(docs);
    }
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "1");
}

void android_cutout(int *left, int *top, int *right, int *bottom)
{
    *left = 0; *top = 0; *right = 0; *bottom = 0;
}

float android_keyboard_cover(void)
{
    return 0.0f;
}
