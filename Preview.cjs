const sharp=require('sharp'),path=require('path');
const target=name=>path.join(__dirname,'..',name);
(async()=>{
 const png=await sharp(target('Assets/Panel.png')).composite([{input:process.argv[2]}]).png().toBuffer();
 await sharp(png).resize(1080).png().toFile(target('docs/Panel.png'));
})();
