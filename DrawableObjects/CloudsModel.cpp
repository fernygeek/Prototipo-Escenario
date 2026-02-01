#include "CloudsModel.h"
#include <glad/glad.h>
#include "../Engine/texture.h"

namespace terrain {

void CloudsModel::setGui() {

	ImGui::Begin("Controles de nubes ");
	//ImGui::TextColored(ImVec4(1, 1, 0, 1), "Post Procesamiento");
	//// ImGui::Text("This is some useful text.");               
	//// Display some text (you can use a format strings too)
	//ImGui::Checkbox("Post-procesado (Desenfoque Gaussiano)", &postProcess);
	//ImGui::Checkbox("Rayos de luz", &enableGodRays);
	ImGui::TextColored(ImVec4(1, 1, 0, 1), "Renderizado de nubes");

	ImGui::SliderFloat("Cobertura", &coverage, 0.0f, 1.0f);
	ImGui::SliderFloat("Velocidad", &cloudSpeed, 0.0f, 5.0E3);
	//ImGui::SliderFloat("Nitidez", &crispiness, 0.0f, 120.0f);
	//ImGui::SliderFloat("Rizos", &curliness, 0.0f, 3.0f);
	//ImGui::SliderFloat("Densidad", &density, 0.0f, 0.1f);
	//ImGui::SliderFloat("Absorción de luz", &absorption, 0.0f, 1.5f);
	//ImGui::Checkbox("Efecto 'polvo de azúcar'", &enablePowder);


	//ImGui::TextColored(ImVec4(1, 1, 0, 1), "Controles del domo");
	//ImGui::SliderFloat("Radio del domo del cielo", &earthRadius, 10000.0f, 5000000.0f);
	//ImGui::SliderFloat("Altura inferior de nubes", &sphereInnerRadius, 1000.0f, 15000.0f);
	//ImGui::SliderFloat("Altura superior de nubes", &sphereOuterRadius, 1000.0f, 40000.0f);

	if (ImGui::SliderFloat("Frecuencia", &perlinFrequency, 0.0f, 4.0f))
		generateWeatherMap();

	//ImGui::TextColored(ImVec4(1, 1, 0, 1), "Color de nubes");
	//glm::vec3 * cloudBottomColor = &cloudColorBottom;
	//ImGui::ColorEdit3("Color de nube", (float*)cloudBottomColor); // Edit 3 floats representing a color

	ImGui::End();
}

CloudsModel::CloudsModel(sceneElements * scene, Skybox * sky) : scene(scene), sky(sky)
{
	initVariables();
	initShaders();
	generateModelTextures();
}

void CloudsModel::initShaders()
{
	auto shaderBuilder = gl::ProgramBuilder();

	_volumetricCloudsShader = shaderBuilder
	.newProgram("volumetricCloudsShader")
	.attachShader(gl::Shader::loadFrom("shaders/volumetric_clouds.comp").value())
	.linkPrograms(true).value();

	postProcessingShader = new ScreenSpaceShader("shaders/clouds_post.frag");

	//compute shaders
	_weatherShader = shaderBuilder.newProgram("weatherMap")
	.attachShader(gl::Shader::loadFrom("shaders/weather.comp").value())
	.linkPrograms(true).value();
}

void CloudsModel::generateModelTextures()
{
	auto programBuilder = gl::ProgramBuilder{};

	/////////////////// TEXTURE GENERATION //////////////////
	if (!perlinTex) {
		//compute shaders
		gl::ShadingProgram comp = programBuilder
		.newProgram("perlinWorley")
		.attachShader(gl::Shader::loadFrom("shaders/perlinworley.comp").value())
		.linkPrograms(true).value();


		//make texture
		this->perlinTex = generateTexture3D(128, 128, 128);
		//compute
		comp.use();
		comp.setVec3("u_resolution", glm::vec3(128, 128, 128));
		std::cout << "computing perlinworley!" << std::endl;
		glActiveTexture(GL_TEXTURE0);
		comp.setInt("outVolTex", 0);
		glBindTexture(GL_TEXTURE_3D, this->perlinTex);
	  	glBindImageTexture(0, this->perlinTex, 0, GL_TRUE, 0, GL_READ_WRITE, GL_RGBA8);
		glDispatchCompute(INT_CEIL(128, 4), INT_CEIL(128, 4), INT_CEIL(128, 4));
		std::cout << "computed!!" << std::endl;
		//glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
		glGenerateMipmap(GL_TEXTURE_3D);
	}

	if (!worley32) {
		//compute shaders
		gl::ShadingProgram worley_git = programBuilder
		.newProgram("worleyComp")
		.attachShader(gl::Shader::loadFrom("shaders/worley.comp").value())
		.linkPrograms(true).value();

		//make texture
		this->worley32 = generateTexture3D(32, 32, 32);

		//compute
		worley_git.use();
		//worley_git.setVec3("u_resolution", glm::vec3(32, 32, 32));
		glActiveTexture(GL_TEXTURE0);
	  	glBindTexture(GL_TEXTURE_3D, this->worley32);
	  	glBindImageTexture(0, this->worley32, 0, GL_TRUE, 0, GL_READ_WRITE, GL_RGBA8);
		std::cout << "computing worley 32!" << std::endl;
		glDispatchCompute(INT_CEIL(32, 4), INT_CEIL(32, 4), INT_CEIL(32, 4));
		std::cout << "computed!!" << std::endl;
		glGenerateMipmap(GL_TEXTURE_3D);
	}


	////////////////////////

	if (!weatherTex) {
		//make texture
		this->weatherTex = generateTexture2D(1024, 1024);

		//compute
		generateWeatherMap();

		seed = scene->seed;
		oldSeed = seed;
	}
}

CloudsModel::~CloudsModel()
{
	delete postProcessingShader;
}

void CloudsModel::update()
{
	seed = scene->seed;
	if (seed != oldSeed) {
		generateWeatherMap();
		oldSeed = seed;
	}
}

void CloudsModel::generateWeatherMap() {
	bindTexture2D(weatherTex, 0);

	_weatherShader.use();
	_weatherShader.setVec3("seed", scene->seed);
	_weatherShader.setFloat("perlinFrequency", perlinFrequency);
	
	std::cout << "generando clima..." << std::endl;
	glDispatchCompute(INT_CEIL(1024, 8), INT_CEIL(1024, 8), 1);
	std::cout << "clima generado!!" << std::endl;

	glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
}

void CloudsModel::initVariables()
{
	cloudSpeed = 450.0;
	coverage = 0.249;
	crispiness = 40.;
	curliness = .1;
	density = 0.02;
	absorption = 1.0;

	earthRadius = 600000.0;
	sphereInnerRadius = 5000.0;
	sphereOuterRadius = 17000.0;

	perlinFrequency = 0.88;

	enableGodRays = false;
	enablePowder = false;
	postProcess = true;

	seed = glm::vec3(0.0, 0.0, 0.0);
	oldSeed = glm::vec3(0.0, 0.0, 0.0);

	cloudColorTop = (glm::vec3(169., 149., 149.)*(1.5f / 255.f));
	cloudColorBottom = (glm::vec3(65., 70., 80.)*(1.5f / 255.f));

	weatherTex = 0;
	perlinTex = 0;
	worley32 = 0;
}

} // namespace terrain